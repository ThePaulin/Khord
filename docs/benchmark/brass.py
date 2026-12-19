"""Optional brass specialist trained on separate IMSLP reductions."""
import csv
import json
from collections import Counter, defaultdict
from pathlib import Path
import sys
import math

from planner import DESKS
from rotate import archive, load
from train import TRAIN
import pilot as p

BRASS = (11,16,23,25,26,28,29,30,45,50,56,58,63,71,86)


def describe(notes):
    n = len(notes)
    pitches = sorted(q for _,_,q,_ in notes)
    return [math.log(n)/3,len({t for t,_,_,_ in notes})/n,
            sum(t%p.GRID==0 for t,_,_,_ in notes)/n,
            sum((e-t)%p.GRID==0 for t,e,_,_ in notes)/n,
            math.log(len({v for t,e,q,v in notes}))/4,
            *[pitches[int((n-1)*k)]/24 for k in (0,.1,.5,.9,1)]]


def agreement(examples,x,k):
    # Abstain outside the observed polyphony range of the brass examples.
    ratios = [y[1] for y,label in examples if label]
    if not ratios or not min(ratios) <= x[1] <= max(ratios):
        return 0.
    nearest = sorted((sum((a-b)**2 for a,b in zip(x,y)),label)
                     for y,label in examples)[:k]
    return sum(label for _,label in nearest)/len(nearest)


def choose_neighbors(examples):
    """Select unanimous neighborhood size by leave-one-pair-out brass F1."""
    def score(k):
        hits = predicted = positives = 0
        for i,(x,label) in enumerate(examples):
            selected = agreement(examples[:i]+examples[i+1:],x,k) == 1
            hits += selected and label
            predicted += selected
            positives += label
        return 2*hits/max(1,predicted+positives)
    return max(range(1,7),key=lambda k:(score(k),k))


def confidence(examples,notes,k=2):
    return agreement(examples,describe(notes),k)


def contexts(notes):
    for note,base,context,_ in p.features(notes,'full'):
        t,e,q,v = note
        yield note,[str((base[1],q//6)),str((base[1],q//6,context[3])),str(q//6)]


def timing_keys(note):
    t,_,q,v = note
    return (f'velocity/{v//16}',f'register/{q//12}',f'grid/{t%p.GRID==0}')


def onset_offset(rows,note,default):
    votes = Counter()
    for key in timing_keys(note):
        row = rows.get(key,{})
        for offset,n in row.items():
            votes[int(offset)] += n/(sum(row.values())+10)
    if not votes:
        return default
    best,score = votes.most_common(1)[0]
    return best if score-votes[0] > .06 else 0


def fit(path,root):
    examples = []
    rows = defaultdict(Counter)
    with archive(path) as z,(root/'manifest.csv').open() as stream:
        for r in csv.DictReader(stream):
            if r['split']=='train':
                folder,i = r['folder'],int(r['id'])
                if i not in TRAIN[folder]:
                    raise ValueError('Unexpected training pair')
                examples.append((describe(p.read(z,i,'solo',folder)[0]),0))
        for i in BRASS:
            inputs,ref,warp,_,_ = load(z,'imslp',i,root/'anchors')
            notes = inputs[0][1]
            examples.append((describe(notes),1))
            targets = defaultdict(set)
            for tick,q,name in ref:
                if name in ('Trumpet','Trombone'):
                    targets[round(tick/p.GRID),q].add((tick,DESKS.index(name)))
            for (t,e,q,v),keys in contexts(notes):
                aligned = warp(t)
                for shift in (-12,0,12):
                    for tick,d in targets[round(aligned/p.GRID),q+shift]:
                        if not shift and abs(tick-aligned)<=p.GRID//8:
                            for timing_key in timing_keys((t,e,q,v)):
                                rows[timing_key][str(tick-aligned)] += 1
                        for key in keys:
                            rows[key][f'{d}/{shift}/{tick-aligned}'] += 1
    (root/'brass.json').write_text(json.dumps([examples,rows,choose_neighbors(examples)],sort_keys=True))


def brass_plan(rows,notes):
    events = []
    for (t,e,q,v),keys in contexts(notes):
        scores = Counter()
        for key,w in zip(keys,(1,2,1)):
            row = rows.get(key,{})
            scale = w/(sum(row.values())+20)
            for token,n in row.items():
                d,shift,dt = map(int,token.split('/'))
                _,lo,hi = p.INSTR[DESKS[d]]
                if lo<=q+shift<=hi and 0<=t+dt<e:
                    scores[d,shift,dt] += n*scale
        if scores:
            d,shift,dt = max(scores,key=scores.get)
            offset = onset_offset(rows,(t,e,q,v),dt)
            if 0<=t+offset<e:
                dt = offset
            events.append((d,0,t+dt,e,q+shift,v))
        else:
            events.append((DESKS.index('Trumpet' if q>=60 else 'Trombone'),0,t,e,q,v))
    return sorted(events,key=lambda n:n[2])


def specialist(root,notes):
    examples,rows,k = json.loads((root/'brass.json').read_text())
    if confidence(examples,notes,k) == 1:
        return brass_plan(rows,notes)
    return None


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
