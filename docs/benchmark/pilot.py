"""Offline paired orchestration experiment. Run from the repository root."""
import csv
import io
import json
import random
import re
import subprocess
import sys
import unicodedata
from collections import Counter, defaultdict, deque
from hashlib import sha256
from itertools import groupby
from pathlib import Path
from zipfile import ZipFile

import mido
from compare import PPQ, matches
from dialogue import changes

WORKS = {1:[0,11,22,28], 2:[29,30,31,32], 3:[33,1,2,3], 4:[4,5,6,7],
         5:[8,9,10], 6:[12,13,14], 7:[15,16,17,18], 8:[19,20,21,23], 9:[24,25,26,27]}
TEST = (1, 5)
GRID = PPQ // 4
INSTR = {name: tuple(map(int, fields)) for name, *fields in re.findall(
    r'Instrument\{"([^"]+)", (\d+), (\d+), (\d+)\}',
    Path('Source/engine/Orchestration.h').read_text())}


def section(track, label):
    if label == 'Violin':
        return 'Violin II' if re.search(r'II|2', track) else 'Violin I'
    if 'Trombone' in label:
        return 'Trombone'
    if track.startswith('Controfagotto'):
        return 'Contrabassoon'
    return {'Horn':'French horn', 'Violoncello':'Cello', 'Contrabass':'Double bass'}.get(label, label)


def read(z, index, kind, folder='liszt_classical_archives', *, durations=False, clip_ends=False):
    """Read piano notes or labeled orchestral attacks and optional note ends."""
    f, = [n for n in z.namelist() if f'/{folder}/{index}/' in n
          and n.endswith('_'+kind+'.mid')]
    midi = mido.MidiFile(file=io.BytesIO(z.read(f)))
    names, labels = list(csv.reader(z.read(f[:-3]+'csv').decode('latin1').splitlines(), delimiter=';'))
    def canonical(name):
        return ''.join(c for c in unicodedata.normalize('NFD', name)
                       if not unicodedata.combining(c)).strip()
    mapping = {canonical(name): label for name, label in zip(names, labels)}
    events, tempo = [], []
    for t in midi.tracks:
        tick = 0
        held = defaultdict(deque)
        name = None
        for msg in t:
            tick += msg.time
            time = round(tick*PPQ/midi.ticks_per_beat)
            if msg.type in ('set_tempo','time_signature'):
                tempo.append((time,msg))
            if msg.type not in ('note_on','note_off'):
                continue
            q = held[msg.channel,msg.note]
            if msg.type == 'note_on' and msg.velocity:
                if kind == 'orch':
                    if name is None:
                        label = {'Flöten':'Flute','Hörner':'Horn','Hörner F':'Horn'}.get(t.name) or mapping[canonical(t.name)]
                        name = section(t.name,label)
                    if durations:
                        q.append(time)
                    else:
                        events.append((time,msg.note,name))
                else:
                    q.append((time,msg.velocity))
            elif q:
                attack = q.popleft()
                if kind == 'orch':
                    events.append((attack,max(attack+1,time),msg.note,name))
                else:
                    start,v = attack
                    events.append((start,max(start+1,time),msg.note,v))
        if clip_ends:
            # Some excerpts end while score notes are held.
            for (_, pitch), attacks in held.items():
                for attack in attacks:
                    start, value = (attack, name) if kind == 'orch' else attack
                    events.append((start, max(start+1,time), pitch, value))
        elif any(held.values()):
            raise ValueError((f,'unpaired notes'))
    return sorted(events), tempo, f


def align(piano, ref, exe):
    def masks(notes):
        bins = defaultdict(int)
        for t,p in notes:
            bins[round(t/GRID)] |= 1 << (p%12)
        keys = sorted(bins)
        return keys, ' '.join(map(str,[len(keys)]+[bins[k] for k in keys]))+'\n'
    x,a = masks((t,p) for t,_,p,_ in piano)
    y,b = masks((t,p) for t,p,_ in ref)
    raw = subprocess.check_output([exe], input=a+b, text=True)
    pairs = [tuple(map(int,line.split())) for line in raw.splitlines()][::-1]
    # Local modal offset suppresses isolated ornament matches.
    offsets = defaultdict(list)
    for i,j in pairs:
        offsets[x[i]//16].append(y[j]-x[i])
    keys = sorted(offsets)
    shift = {k:Counter(offsets[k]).most_common(1)[0][0]*GRID for k in keys}
    cache = {}
    def warp(t):
        k = t//(4*PPQ)
        if k not in cache:
            cache[k] = shift[min(keys,key=lambda v:abs(k-v))]
        return t+cache[k]
    return warp, [len(pairs),len(x),len(y)]


def chords(notes):
    """Infer one triad per sounding quarter. Discard melody, voicing and dynamics."""
    weights = defaultdict(Counter)
    for t,e,p,_ in notes:
        for b in range(t//PPQ,(e-1)//PPQ+1):
            weights[b][p%12] += min(e,(b+1)*PPQ)-max(t,b*PPQ)
    shapes = [(r,r+d,r+f) for r in range(12) for d,f in [(4,7),(3,7),(3,6),(4,8)]]
    out = []
    for b,w in sorted(weights.items()):
        shape = max(shapes,key=lambda s:sum(w[n%12] for n in s)+0.1*w[s[0]])
        for n in shape:
            out.append((b*PPQ,(b+1)*PPQ,48+n,80))
    return out


def features(notes, mode):
    last = None
    for t,group in groupby(notes,key=lambda n:n[0]):
        block = sorted(group,key=lambda n:n[2])
        high = block[-1][2]
        gap = t-last[0] if last else 2*PPQ
        direction = 0 if gap>PPQ else (high>last[1])-(high<last[1])
        for i,(_,end,p,v) in enumerate(block):
            role = 'top' if i==len(block)-1 else 'bass' if not i else 'inner'
            base = (mode,role,p//12)
            context = base+(min(len(block),4),direction,end-t<PPQ//2,v>=85,gap<PPQ//2)
            yield (t,end,p,v),base,context,gap
        last = t,high


class Planner:
    def __init__(self):
        self.counts = defaultdict(Counter)

    def process(self, notes, mode, labels=None, warp=None):
        previous = {}
        output = []
        active = {}
        for (t,e,p,v),base,context,gap in features(notes,mode):
            role = base[1]
            old,when = previous.get(role,('',-PPQ*2))
            key = base+('after',old if t-when<=PPQ and gap<=PPQ else '')
            keys = [base,context,key]
            if labels is not None:
                target = labels.get((round(warp(t)/GRID),p),set())
                for k in keys:
                    self.counts[k].update(sorted(target))
                    self.counts[k]['total'] += 1
                if target:
                    previous[role] = min(target),t
                continue
            scores = Counter()
            for k,weight in zip(keys,(1,3,1)):
                row = self.counts.get(k,{})
                for name,count in row.items():
                    if name != 'total' and INSTR[name][1]<=p<=INSTR[name][2]:
                        scores[name] += weight*count/(row['total']+15)
            choices = scores.most_common(2)
            if not choices:
                choices = [(next((n for n,(_,lo,hi) in INSTR.items() if lo<=p<=hi),
                                 'Double bass' if p<40 else 'Violin I'),1)]
            previous[role] = choices[0][0],t
            for name,s in choices:
                if s < .55*choices[0][1]:
                    continue
                program,lo,hi = INSTR[name]
                pitch = p
                while pitch<lo:
                    pitch += 12
                while pitch>hi:
                    pitch -= 12
                prior = active.get((name,pitch))
                if prior and prior[3]>t:
                    if prior[2]==t:
                        prior[3] = max(e,prior[3])
                        continue
                    prior[3] = t
                event = [name,program,t,e,pitch,v]
                active[name,pitch] = event
                output.append(event)
        return output


def adaptive(exe, notes):
    payload = str(PPQ)+'\n'+''.join('%d %d %d %d\n'%n for n in notes)
    raw = subprocess.check_output([exe,'adaptive'],input=payload,text=True)
    return [(n,*map(int,row)) for n,*row in csv.reader(io.StringIO(raw))]


def score(ref,output,warp):
    events = [(warp(t),p,n) for n,_,t,_,p,_ in output]
    a,b = changes(ref),changes(events)
    return [len(ref),len(events),matches(ref,events,0),matches(ref,events,PPQ//8),
            len(a),len(b),len(a & b)]


def metrics(counts):
    a,b,h,r,x,y,z = counts
    return [h/b,h/a,2*h/(a+b),2*r/(a+b),2*z/(x+y)]


def export(path,events,tempo):
    midi = mido.MidiFile(ticks_per_beat=PPQ)
    def track(messages):
        tr = midi.add_track()
        last = 0
        for tick,_,msg in sorted(messages,key=lambda x:x[:2]):
            tr.append(msg.copy(time=tick-last))
            last = tick
    track([(t,0,msg) for t,msg in tempo])
    channels = iter(i for i in range(16) if i!=9)
    for name,group in groupby(sorted(events),key=lambda n:n[0]):
        ch = next(channels)
        messages = []
        for _,program,t,e,p,v in group:
            for tick,order,kind in [(t,2,'note_on'),(e,1,'note_off')]:
                messages.append((tick,order,mido.Message(kind,channel=ch,note=p,velocity=v if order==2 else 0)))
        track([(0,0,mido.Message('program_change',channel=ch,program=program))]+messages)
    midi.save(path)
    recovered = []
    for tr in mido.MidiFile(path).tracks[1:]:
        tick = 0
        held = {}
        for msg in tr:
            tick += msg.time
            if msg.type=='program_change':
                program = msg.program
            if msg.type=='note_on':
                assert msg.note not in held
                held[msg.note] = tick,msg.velocity
            if msg.type=='note_off':
                t,v = held.pop(msg.note)
                recovered.append((program,t,tick,msg.note,v))
        assert not held
    assert sorted(recovered)==sorted(tuple(row[1:]) for row in events)


def main(archive,engine,anchors,directory):
    root = Path(directory)
    blind = root/'listen'
    blind.mkdir(parents=True,exist_ok=False)
    for name in ('ballot.csv','listening.txt'):
        (blind/name).write_bytes(Path(__file__).with_name(name).read_bytes())
    assert sha256(Path(archive).read_bytes()).hexdigest()=='79e70d651f179e7cc674db6b9113b17d290da3eb93a0e43f3dcecf74dbda3d75'
    z = ZipFile(archive)
    planner = Planner()
    manifest,results,key = [],[],{}
    totals = defaultdict(Counter)
    fixed = defaultdict(Counter)
    assert sorted(sum(WORKS.values(),[]))==list(range(34))
    for test in (False,True):
        for work,indices in WORKS.items():
            if (work in TEST)!=test:
                continue
            for i in indices:
                piano,tempo,pf = read(z,i,'solo')
                ref,_,rf = read(z,i,'orch')
                print(work,i,rf,flush=True)
                warp,coverage = align(piano,ref,anchors)
                manifest.append([work,i,'test' if test else 'train',pf,rf,*coverage])
                labels = defaultdict(set)
                if not test:
                    for t,p,n in ref:
                        if n in INSTR:
                            labels[round(t/GRID),p].add(n)
                for mode,notes in [('full',piano),('chords',chords(piano))]:
                    if not test:
                        planner.process(notes,mode,labels,warp)
                        continue
                    systems = ['planner','adaptive']
                    if (work,mode) not in key:
                        random.SystemRandom().shuffle(systems)
                        key[work,mode] = systems
                    for side,system in zip('AB',key[work,mode]):
                        out = planner.process(notes,mode) if system=='planner' else adaptive(engine,notes)
                        counts = score(ref,out,warp)
                        totals[work,mode,system].update(dict(enumerate(counts)))
                        # One constant pickup offset, without any local corrections.
                        first = warp(0)
                        straight = score(ref,out,lambda tick:tick+first)
                        fixed[work,mode,system].update(dict(enumerate(straight)))
                        results.append([work,i,mode,system,*counts,*metrics(counts)])
                        export(blind/f'{work}-{mode}-{indices.index(i)+1}-{side}.mid',out,tempo)
        if not test:
            (root/'model.json').write_text(json.dumps(list(planner.counts.items())))
    def write(name,header,rows):
        with (root/name).open('w',newline='') as f:
            w = csv.writer(f,lineterminator='\n')
            w.writerow(header.split())
            w.writerows(rows)
    write('key.csv','work mode A B',[(*k,*v) for k,v in key.items()])
    write('split.csv','work id split piano reference anchors piano_bins ref_bins',manifest)
    for k,c in totals.items():
        counts = [c[j] for j in range(7)]
        results.append([k[0],'all',*k[1:],*counts,*metrics(counts)])
    write('fixed.csv','work mode system precision recall f1 tolerant_f1 change_f1',
          [(*k,*metrics([c[j] for j in range(7)])) for k,c in sorted(fixed.items())])
    write('scores.csv','work id mode system target output hits tolerant_hits target_changes output_changes matched_changes precision recall f1 tolerant_f1 change_f1',sorted(results,key=str))


if __name__=='__main__':
    main(*sys.argv[1:])
