"""Fit octave doublings from the aligned full reduction training pairs."""
import csv
import json
import sys
from collections import Counter, defaultdict
from pathlib import Path

import pilot as p
from planner import DESKS
from rotate import archive, load
from train import TRAIN


def tones(notes):
    for note,base,context,gap in p.features(notes,'full'):
        t,end,q,v = note
        yield note, (str((base[1],q//4)),str((base[1],q//4,context[3],context[5])))


def fit(path,root):
    rows = defaultdict(Counter)
    with archive(path) as z, (root/'manifest.csv').open() as stream:
        for r in csv.DictReader(stream):
            if r['split'] != 'train':
                continue
            folder,i = r['folder'],int(r['id'])
            if i not in TRAIN[folder]:
                raise ValueError('Outside training split')
            inputs,ref,warp,labels,_ = load(z,folder,i,root/'anchors')
            notes = inputs[0][1]
            attacks = {(t,q) for t,_,q,_ in notes}
            for (t,_,q,_),keys in tones(notes):
                for shift in (-12,12):
                    if (t,q+shift) in attacks:
                        continue
                    targets = labels.get((round(warp(t)/p.GRID),q+shift),())
                    for key in keys:
                        row = rows[key+str(shift)]
                        row['total'] += 1
                        row.update(name for name in targets if name in DESKS)
    (root/'octaves.json').write_text(json.dumps(rows,sort_keys=True,separators=(',',':')))


def candidates(rows,notes):
    attacks = {(t,q) for t,_,q,_ in notes}
    for (t,end,q,v),keys in tones(notes):
        for shift in (-12,12):
            if (t,q+shift) in attacks:
                continue
            scores = Counter()
            for key,w in zip(keys,(.3,.7)):
                row = rows.get(key+str(shift))
                if row:
                    for name,n in row.items():
                        if name != 'total' and p.INSTR[name][1]<=q+shift<=p.INSTR[name][2]:
                            scores[name] += w*n/(row['total']+25)
            if scores:
                name,score = scores.most_common(1)[0]
                yield score,(DESKS.index(name),1,t,end,q+shift,v)


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
