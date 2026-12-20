"""Estimate desk probabilities from sustained and adjacent piano voices."""
import csv
import json
import sys
from collections import Counter,defaultdict
from pathlib import Path

import pilot as p
from planner import DESKS
from rotate import archive,load
from train import TRAIN


def contexts(notes):
    # A note can belong to a staggered attack or continue over a new one.
    bins = defaultdict(list)
    for t,end,q,v in notes:
        bins[round(t/p.GRID)].append((end,q,v))
    held = {}
    for tick,block in bins.items():
        held = {q:end for q,end in held.items() if end>tick*p.GRID}
        for end,q,_ in block:
            held[q] = max(end,held.get(q,0))
        pitches = sorted(held)
        local = [q for j in range(tick-4,tick+5) for _,q,_ in bins.get(j,())]
        low,high = min(local),max(local)
        order = {q:i for i,q in enumerate(pitches)}
        for end,q,v in block:
            i = order[q]
            role = min(2,i),min(2,len(pitches)-1-i)
            position = round(4*(q-low)/max(1,high-low))
            yield (str((q//4,*role)),str((q//4,position)),
                   str((q//6,*role,position,end-tick*p.GRID<p.PPQ//2)),
                   str((q//4,*role,min(5,len(block)))))


def fit(path,root):
    rows = defaultdict(Counter)
    with archive(path) as z,(root/'manifest.csv').open() as stream:
        for r in csv.DictReader(stream):
            if r['split']!='train':
                continue
            folder,i = r['folder'],int(r['id'])
            if i not in TRAIN[folder]:
                raise ValueError('Outside training split')
            inputs,_,warp,labels,_ = load(z,folder,i,root/'anchors')
            notes = inputs[0][1]
            for (t,end,q,v),keys in zip(notes,contexts(notes),strict=True):
                names = labels.get((round(warp(t)/p.GRID),q),())
                for key in keys:
                    rows[key]['total'] += 1
                    rows[key].update(n for n in names if n in DESKS)
    (root/'voices.json').write_text(json.dumps(rows,sort_keys=True,separators=(',',':')))


def estimates(rows,notes):
    for (_,_,q,_),keys in zip(notes,contexts(notes),strict=True):
        scores = Counter()
        weight = 0
        for key in keys:
            row = rows.get(key,{})
            size = row.get('total',0)
            weight += size/(size+30)
            for name,n in row.items():
                if name!='total' and p.INSTR[name][1]<=q<=p.INSTR[name][2]:
                    scores[DESKS.index(name)] += n/(size+30)
        yield {d:s/weight for d,s in scores.items()}


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
