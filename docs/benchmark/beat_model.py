"""Predict orchestral attacks directly from adjacent block chords."""
import csv
import json
import sys
from collections import Counter, defaultdict
from itertools import groupby
from pathlib import Path

import pilot as p
from planner import DESKS, engine
from rotate import archive, load
from train import TRAIN


def frames(notes):
    beats = []
    for t,g in groupby(sorted(notes),lambda n:n[0]):
        block = list(g)
        chord = tuple(sorted(set(n[2]%12 for n in block)))
        beats.append((t,max(n[1] for n in block),chord,max(n[3] for n in block)))
    for i,(t,end,chord,v) in enumerate(beats):
        before = beats[i-1][2] if i and beats[i-1][1] == t else ()
        after = beats[i+1][2] if i+1<len(beats) and beats[i+1][0] == end else ()
        for start in range(t,end,p.PPQ):
            prev = before if start == t else chord
            nxt = after if start+p.PPQ >= end else chord
            keys = [(str(chord),1), (str((chord,prev==chord,nxt==chord)),2),
                    (str((prev,chord)),2), (str((chord,nxt)),2),
                    (str((chord,start//p.PPQ%2)),1)]
            yield start,min(end,start+p.PPQ),v,keys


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
            events = defaultdict(set)
            for tick,q,name in ref:
                if name in DESKS and p.INSTR[name][1]<=q<=p.INSTR[name][2]:
                    events[tick].add((q,DESKS.index(name)))
            for start,end,v,keys in frames(inputs[1][1]):
                targets = [f'{dt}/{q}/{desk}' for dt in range(0,p.PPQ,p.GRID)
                           for q,desk in events.get(warp(start+dt),())]
                for key,_ in keys:
                    rows[key]['total'] += 1
                    rows[key].update(targets)
    (root/'beat.json').write_text(json.dumps(rows,sort_keys=True,separators=(',',':')))


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
