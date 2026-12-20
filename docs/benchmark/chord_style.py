"""Estimate ensemble from harmonic motion, using only supplied chord notes."""
import csv
import json
import math
import sys
from collections import Counter,defaultdict
from itertools import groupby
from pathlib import Path

from brass import BRASS
from planner import DESKS
from rotate import archive, load
from train import TRAIN
import pilot as p


def progression(notes):
    return [(t,tuple(sorted(set(q%12 for _,_,q,_ in block))))
            for t,block in groupby(sorted(notes),lambda n:n[0])]


def describe(notes):
    seq = progression(notes)
    chords = [c for t,c in seq]
    n = len(seq)
    common = Counter(len(set(a)&set(b)) for a,b in zip(chords,chords[1:]))
    counts = Counter(chords)
    return [math.log(n)/4,len(counts)/n, max(counts.values())/n,
            sum(b-a>p.PPQ for (a,_),(b,_) in zip(seq,seq[1:]))/n,
            *[common[k]/n for k in range(4)],
            *[sum(a==b for a,b in zip(chords,chords[k:]))/n for k in (2,3,4,8)]]


def neighbors(examples,x):
    return sorted((sum((a-b)**2 for a,b in zip(x,y)),label) for y,label in examples)


def fit(path,root):
    examples = []
    rows = defaultdict(Counter)
    with archive(path) as z,(root/'manifest.csv').open() as stream:
        for r in csv.DictReader(stream):
            if r['split']!='train':
                continue
            folder,i = r['folder'],int(r['id'])
            if i not in TRAIN[folder]:
                raise ValueError('Outside training split')
            notes = p.read(z,i,'solo',folder)[0]
            examples.append((describe(p.chords(notes)),0))
        for i in BRASS:
            inputs,ref,warp,_,_ = load(z,'imslp',i,root/'anchors')
            chords = inputs[1][1]
            examples.append((describe(chords),1))
            events = defaultdict(set)
            for tick,q,name in ref:
                if name in ('Trumpet','Trombone') and p.INSTR[name][1]<=q<=p.INSTR[name][2]:
                    events[round(tick/p.GRID)].add((tick,q,DESKS.index(name)))
            for t,_,pitch,_ in chords:
                start = warp(t)
                for tick,q,d in events[round(start/p.GRID)]:
                    if (q-pitch)%12==0 and 0<=tick-start<p.GRID//2:
                        rows[str(pitch%12)][f'{d}/{q}/{tick-start}'] += 1
    (root/'style.json').write_text(json.dumps([examples,rows],sort_keys=True))


def layers(root,notes):
    examples,rows = json.loads((root/'style.json').read_text())
    votes = sum(y for _,y in neighbors(examples,describe(notes))[:5])
    if votes<4:
        return
    for t,block in groupby(notes,lambda n:n[0]):
        ranked = []
        for _,end,pitch,v in block:
            row = rows.get(str(pitch%12),{})
            weight = sum(row.values())+10
            for token,count in row.items():
                d,q,dt = map(int,token.split('/'))
                if t+dt<end:
                    ranked.append((count/weight,(d,1,t+dt,end,q,v)))
        for _,event in sorted(ranked,reverse=True)[:2]:
            yield event


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
