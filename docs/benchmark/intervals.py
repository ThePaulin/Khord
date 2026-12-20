"""Learn orchestral attacks between source onsets, relative to outer voices."""
import csv
import json
import sys
from bisect import bisect_left
from collections import Counter, defaultdict
from itertools import groupby
from pathlib import Path

import pilot as p
from planner import DESKS
from rotate import archive, load
from train import TRAIN


def anchors(notes, mode):
    blocks = [(t,list(g)) for t,g in groupby(notes,key=lambda n:n[0])]
    for i,(t,block) in enumerate(blocks):
        end = min(t+p.PPQ,max(n[1] for n in block))
        if i+1 < len(blocks):
            end = min(end,blocks[i+1][0])
        low,high = min(n[2] for n in block),max(n[2] for n in block)
        duration = min(4,round((end-t)/p.GRID))
        for role,q in [('high',high),('low',low)]:
            if high==low and role=='low':
                continue
            base = (mode,role,q//6,duration)
            keys = (str(base),str((*base, min(4,len(block)),(high-low)%12)))
            yield t,end,q,max(n[3] for n in block),keys


def fit(path,root):
    data = {}
    with archive(path) as z, (root/'manifest.csv').open() as stream:
        train = [r for r in csv.DictReader(stream) if r['split']=='train']
        tables = defaultdict(Counter)
        for r in train:
            folder,i = r['folder'],int(r['id'])
            if i not in TRAIN[folder]:
                raise ValueError('Outside training split')
            inputs,ref,warp,_,_ = load(z,folder,i,root/'anchors')
            events = [(t,q,DESKS.index(n)) for t,q,n in ref if n in DESKS]
            times = [t for t,q,d in events]
            for mode,notes in inputs:
                for t,end,q,v,keys in anchors(notes,mode):
                    start = warp(t)
                    targets = {(tick-start,pitch-q,desk) for tick,pitch,desk in
                               events[bisect_left(times,start):bisect_left(times,start+end-t)]}
                    for key in keys:
                        tables[key]['total'] += 1
                        tables[key].update(targets)
    for key,row in tables.items():
        total = row.pop('total')
        if total >= 10:
            data[key] = [total,sorted([n,*event] for event,n in row.items() if n>=3)]
    (root/'intervals.json').write_text(json.dumps(data,sort_keys=True,separators=(',',':')))


def proposals(rows,notes,mode):
    for t,end,q,v,keys in anchors(notes,mode):
        scores = Counter()
        weight = 0
        for key,w in zip(keys,(1,3)):
            if key not in rows:
                continue
            total,events = rows[key]
            scale = w/(total+40)
            weight += scale*total
            for n,dt,dq,d in reversed(events):
                if n < total*.015:
                    break
                _,lo,hi = p.INSTR[DESKS[d]]
                if t+dt<end and lo<=q+dq<=hi:
                    scores[d,t+dt,q+dq] += scale*n
        for (desk,start,pitch),value in scores.most_common(12):
            yield value/weight,(desk,0,start,end,pitch,v)


def augment(plan,events,threshold):
    occupied = {(d,t,q) for d,_,t,_,q,_ in plan}
    out = list(plan)
    for score,event in events:
        d,_,t,_,q,_ = event
        if score >= threshold and (d,t,q) not in occupied:
            out.append(event)
            occupied.add((d,t,q))
    return sorted(out,key=lambda n:(n[2],n[1]))


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
