"""Learn within-grid attack timing from paired reductions."""
import csv
import json
import sys
from collections import Counter, defaultdict
from itertools import groupby
from pathlib import Path

from planner import DESKS, rhythm_plan
from rotate import archive, load
from train import TRAIN
import pilot as p


def timing_keys(notes):
    # Learn whether the reduction uses a grid, triplets or humanized attacks.
    freq = Counter(t%p.GRID for t,_,_,_ in notes)
    grid = int(4*freq[0]/len(notes))
    subdivision = min(4,len(freq))
    previous = -p.PPQ
    for t,group in groupby(notes,lambda n:n[0]):
        block = list(group)
        delta = t-round(t/p.GRID)*p.GRID
        beat = round(t/p.GRID)%4
        texture = min(len(block),4)
        gap = min(4,round((t-previous)/p.GRID))
        previous = t
        yield t,block,[(str(key),weight) for key,weight in (
            ((delta,),1),((delta,beat),2),((delta,beat,grid,subdivision),4),
            ((delta,beat,grid,gap,texture),2))]


def fit(path,root):
    rows = defaultdict(Counter)
    with archive(path) as z, (root/'manifest.csv').open() as stream:
        for r in csv.DictReader(stream):
            if r['split'] != 'train':
                continue
            folder,i = r['folder'],int(r['id'])
            if i not in TRAIN[folder]:
                raise ValueError('Outside training split')
            inputs,ref,warp,_,_ = load(z,folder,i,root/'anchors')
            offsets = defaultdict(Counter)
            for tick,q,name in ref:
                if name in DESKS:
                    offsets[round(tick/p.GRID),q][tick] += 1
            for t,block,keys in timing_keys(inputs[0][1]):
                aligned = warp(t)
                counts = Counter()
                for _,_,q,_ in block:
                    for tick,n in offsets[round(aligned/p.GRID),q].items():
                        if abs(tick-aligned) <= p.GRID//2:
                            counts[tick-aligned] += n
                for key,_ in keys:
                    rows[key].update(counts)
    (root/'timing.json').write_text(json.dumps(rows,sort_keys=True,separators=(',',':')))


def retime(rows,notes,plan,learned=False):
    shifts = {}
    histogram = Counter(t%p.GRID for t,_,_,_ in notes)
    expressive = sum(n >= .1*len(notes) for n in histogram.values()) >= 3
    if not expressive:
        return rhythm_plan(plan,repeat=False)
    if not learned:
        return sorted(plan,key=lambda event:(event[2],event[1]))
    for t,block,keys in timing_keys(notes):
        votes = Counter()
        for key,w in keys:
            row = rows.get(key,{})
            scale = w/(sum(row.values())+25)
            for offset,n in row.items():
                votes[int(offset)] += scale*n
        proposed = t+(votes.most_common(1)[0][0] if votes else 0)
        shifts[t] = proposed if 0 <= proposed < min(n[1] for n in block) else t
    return sorted(((d,l,shifts[t],end,q,v) for d,l,t,end,q,v in plan),
                  key=lambda event:(event[2],event[1]))


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
