"""Choose timing policy from training-only paired note agreement."""
import csv
import json
import sys
from collections import Counter
from pathlib import Path

from timing import archive, load, p, retime, TRAIN
from planner import DESKS, rhythm_plan


def fingerprint(notes):
    counts = Counter(t%p.GRID for t,_,_,_ in notes)
    probs = [n/len(notes) for n in counts.values()]
    return [counts[0]/len(notes), max(probs),sum(v*v for v in probs),
            sum(n for k,n in counts.items() if min(k,p.GRID-k)<=p.GRID//8)/len(notes),
            len(set(n[0] for n in notes))/len(notes)]


def fit(path,root):
    timing = json.loads((root/'timing.json').read_text())
    records = []
    with archive(path) as z, (root/'manifest.csv').open() as stream:
        for r in csv.DictReader(stream):
            if r['split']!='train':
                continue
            folder,i = r['folder'],int(r['id'])
            if i not in TRAIN[folder]:
                raise ValueError('Outside training split')
            inputs,ref,warp,_,_ = load(z,folder,i,root/'anchors')
            notes = inputs[0][1]
            target = Counter((t,q) for t,q,name in ref if name in DESKS)
            raw = [(0,0,*n) for n in notes]
            scores = []
            for plan in (retime(timing,notes,raw,learned=True),raw,rhythm_plan(raw,False)):
                output = Counter((warp(t),q) for _,_,t,e,q,v in plan)
                scores.append(sum((output & target).values())/len(notes))
            records.append((fingerprint(notes),scores))
    (root/'timing_policy.json').write_text(json.dumps(records))


def select(records,notes):
    point = fingerprint(notes)
    neighbors = sorted((sum((a-b)**2 for a,b in zip(point,x)),scores)
                       for x,scores in records)[:7]
    return max(range(3),key=lambda k:sum(s[k]/(.01+d) for d,s in neighbors))


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
