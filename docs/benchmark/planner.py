"""Offline phrase and note planner. Inputs use the benchmark's 384 PPQ."""
import csv
import io
import json
import subprocess
from collections import Counter, defaultdict
from pathlib import Path

import pilot as p
from mood import PALETTES, condition

DESKS = ('Trumpet', 'French horn', 'Trombone', 'Tuba', 'Violin I', 'Violin II',
         'Viola', 'Cello', 'Double bass', 'Flute', 'Oboe', 'Clarinet',
         'Bassoon', 'Contrabassoon')


def engine(exe, notes, light, doubling=True, counter=False, plan=None):
    header = (p.PPQ, int(light), int(doubling), int(counter), int(plan is None), len(notes))
    payload = [header, *notes, *(plan or [])]
    raw = subprocess.check_output([exe], text=True, input=''.join(
        ' '.join(map(str, row))+'\n' for row in payload))
    if plan is None:
        voiced = sorted(tuple(map(int, row.split())) for row in raw.splitlines())
        if not voiced:
            raise ValueError('Cannot voice progression')
        return voiced
    return [(name,*map(int,row)) for name,*row in csv.reader(io.StringIO(raw))]


def phrases(notes):
    # Start a new phrase at a rest or after eight quarters.
    block = []
    end = 0
    for note in notes:
        if block and (note[0]-end >= p.PPQ or note[0]-block[0][0] >= 8*p.PPQ):
            yield block
            block = []
            end = 0
        block.append(note)
        end = max(end, note[1])
    if block:
        yield block


def rhythm_plan(plan, repeat=True):
    """Snap small onset deviations and rearticulate sustained upper strings."""
    events = []
    for desk, layer, start, end, pitch, velocity in plan:
        nearest = round(start / p.GRID) * p.GRID
        if abs(nearest-start) <= p.GRID//4 and nearest < end:
            start = nearest
        split = start + p.PPQ//2
        if repeat and desk in (DESKS.index('Violin I'), DESKS.index('Violin II')) and end-start >= p.PPQ:
            events.append((desk,layer,start,split,pitch,velocity))
            start = split
            velocity = max(1, velocity*4//5)
        events.append((desk,layer,start,end,pitch,velocity))
    return sorted(events, key=lambda event: (event[2], event[1]))


class Model:
    def __init__(self):
        self.rows = defaultdict(Counter)

    def save(self, path):
        Path(path).write_text(json.dumps([1, DESKS, sorted(self.rows.items(), key=lambda item: repr(item[0]))],
                                         sort_keys=True, separators=(',', ':')))

    @classmethod
    def load(cls, path):
        version, desks, rows = json.loads(Path(path).read_text())
        if version != 1 or tuple(desks) != DESKS:
            raise ValueError('Incompatible planner')
        model = cls()
        model.rows.update((tuple(key), Counter(row)) for key,row in rows)
        return model

    def process(self, notes, mode, light=False, labels=None, warp=None, predictions=None,
                *, joint=False):
        training = labels is not None
        previous, leaders = {}, {}
        plan = []
        for block in phrases(notes):
            energy = sum(n[3] for n in block)//len(block)
            spread = max(n[2] for n in block)-min(n[2] for n in block)
            texture = (min(4,len(block)//8), energy//24, spread//12)
            votes = defaultdict(Counter)
            for note, base, context, gap in p.features(block, mode):
                t,end,pitch,v = note
                role = base[1]
                old,when = previous.get(role, ('', -10*p.PPQ))
                leader = leaders.get(role, '')
                # Pitch boundaries between desks rarely coincide with octaves.
                register = (mode, role, 'pitch', pitch)
                keys = [(base,1), (context,2), (register,3),
                        (register+(context[3],context[5]),4),
                        (register+('beat',t % p.PPQ == 0),2),
                        (base+('local',old if t-when <= p.PPQ else ''),1),
                        (base+('phrase',*texture,leader),2),
                        ((mode,role,'handoff',leader,*texture[:2]),1)]
                if training:
                    tick = round(warp(t)/p.GRID)
                    targets = set()
                    for shift in ((0,) if mode == 'full' else (0,-12,12,24,-24)):
                        for name in labels.get((tick,pitch+shift), ()):
                            if name in DESKS:
                                targets.add((name,shift))
                    for key,_ in keys:
                        row = self.rows[key]
                        row['total'] += 1
                        row['double'] += len(targets)>1
                        for name,shift in targets:
                            row[f'{name}/{shift}'] += 1
                    if targets:
                        primary = min(targets,key=lambda x:(abs(x[1]),x[0]))[0]
                        previous[role] = primary,t
                        votes[role][primary] += 1
                    continue

                scores = Counter()
                density = weight = 0
                for key,w in keys:
                    row = self.rows.get(key)
                    if not row:
                        continue
                    factor = w/(row['total']+15)
                    weight += factor*row['total']
                    density += factor*row['double']
                    for token,n in row.items():
                        if '/' not in token:
                            continue
                        name,offset = token.split('/')
                        q = pitch+int(offset)
                        _,lo,hi = p.INSTR[name]
                        if lo <= q <= hi:
                            preference = 1.5 if mode == "chords" and name in DESKS[4:9] else 1.0
                            if light:
                                preference = 1.8 if name in DESKS[9:13] else .35 if name in DESKS[:4] else 1
                            scores[name,q] += factor*n*preference
                if not scores:
                    name = next((n for n in DESKS if p.INSTR[n][1]<=pitch<=p.INSTR[n][2]),
                                'Double bass' if pitch<40 else 'Violin I')
                    scores[name,pitch] = 1
                if predictions is not None:
                    predictions.append((note,{
                        (DESKS.index(n), q) if joint else DESKS.index(n): s / max(weight, .001)
                        for (n, q), s in scores.items()
                    }))
                ranked = sorted(scores, key=lambda x:(-scores[x],x))
                name,q = ranked[0]
                votes[role][name] += 1
                previous[role] = name,t
                plan.append((DESKS.index(name),0,t,end,q,v))
                threshold = (.86 if light else .84)-.45*density/max(weight,.001)
                for other in ranked[1:]:
                    if other[0] != name and scores[other] >= threshold*scores[name,q]:
                        plan.append((DESKS.index(other[0]),1,t,end,other[1],v))
                        break
            leaders = {role:row.most_common(1)[0][0] for role,row in votes.items()}
        return plan

    def generate(self, exe, notes, mode, light=False, doubling=True, counter=False, rhythm=False,
                 mood=None, *, layer_model=None):
        if not notes or len(notes)>20000 or mode not in ('full','chords'):
            raise ValueError('Expected 1–20000 notes in full or chords mode')
        notes = sorted(notes)
        light = light or mood in ('chamber','thin')
        voiced = engine(exe,notes,light) if mode=='chords' else notes
        if mood:
            predictions = []
            self.process(voiced,mode,light,predictions=predictions)
            plan = condition(predictions,mood,DESKS,doubling and layer_model is None)
            if doubling and layer_model is not None:
                from layer_policy import add_layers
                plan = add_layers(plan, predictions, mood, mode, layer_model)
        else:
            plan = self.process(voiced,mode,light)
        if rhythm:
            plan = rhythm_plan(plan, repeat=mode == 'chords')
        return engine(exe,notes,light,doubling,counter,plan)


def main():
    import argparse
    import mido
    from compare import piano_notes

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--root', type=Path, default=Path('build/planner'))
    parser.add_argument('--mode', choices=['full','chords'], default='full')
    parser.add_argument('--mood', choices=sorted(PALETTES))
    parser.add_argument('--layer-model', type=Path, help='Use learned layers with the requested mood')
    parser.add_argument('--line-model', type=Path, help='Use phrase-aware section scoring for piano')
    parser.add_argument('--light', action='store_true')
    parser.add_argument('--no-doubling', action='store_true')
    parser.add_argument('--rhythm', action='store_true', help='Experimental timing and string repeats')
    parser.add_argument('--hybrid', action='store_true', help='Combine count and temporal predictions')
    parser.add_argument('--sequence', action='store_true', help='Experimental temporal model with default settings')
    parser.add_argument('--counter', action='store_true')
    args = parser.parse_args()
    if args.mood and (args.sequence or args.hybrid or args.light):
        parser.error('--mood uses the count planner and selects its own palette')
    if args.layer_model and not args.mood:
        parser.error('--layer-model requires --mood')
    if args.line_model and (args.mode != 'full' or args.mood or args.light or args.rhythm
                            or args.hybrid or args.sequence):
        parser.error('--line-model uses full piano input and its own section assignment')
    if args.output.exists():
        parser.error('Choose a new output path')
    midi = mido.MidiFile(args.source)
    if midi.type == 2 or midi.ticks_per_beat <= 0:
        parser.error('Expected type 0 or 1 MIDI with a musical timebase')
    tempo = []
    for track in midi.tracks:
        tick = last = 0
        for msg in track:
            tick += msg.time
            now = round(tick*p.PPQ/midi.ticks_per_beat)
            msg.time = now-last
            last = now
            if msg.type in ('set_tempo','time_signature'):
                tempo.append((now,msg))
    midi.ticks_per_beat = p.PPQ
    if args.hybrid:
        if args.sequence or args.light or args.no_doubling or args.counter or args.rhythm:
            parser.error('--hybrid currently supports default settings only')
        args.sequence = True
    if args.sequence:
        if args.light or args.no_doubling or args.counter or args.rhythm:
            parser.error('--sequence currently supports default settings only')
        from sequence_eval import generate, restore
        events = generate(restore(args.root), args.root, piano_notes(midi), args.mode, blend=args.hybrid)
    elif args.line_model:
        from line_sections import LineModel
        events = LineModel.load(args.line_model).generate(
            args.root/'realize', piano_notes(midi), counter=args.counter)
    else:
        model = Model.load(args.root/('mood.json' if args.mood else 'model.json'))
        layer_model = None
        if args.layer_model:
            from layer_policy import LayerModel
            layer_model = LayerModel.load(args.layer_model)
        events = model.generate(args.root/'realize',piano_notes(midi),args.mode,
                                args.light,not args.no_doubling,args.counter,args.rhythm,args.mood,
                                layer_model=layer_model)
    if not events:
        parser.error('No playable events')
    p.export(args.output,events,tempo)


if __name__ == '__main__':
    main()
