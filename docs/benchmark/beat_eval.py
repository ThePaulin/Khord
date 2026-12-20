"""Compare a frozen beat model on both offline chord splits."""
import csv
import json
import sys
from collections import Counter
from pathlib import Path

from beat_model import archive, engine, frames, load, p
from transfer import IMSLP


def rank(rows,keys):
    scores = Counter()
    weight = 0
    for key,w in keys:
        row = rows.get(key)
        if not row:
            continue
        scale = w/(row['total']+32)
        weight += scale*row['total']
        for token,count in row.items():
            if token != 'total':
                scores[token] += scale*count
    return [(score/weight,*map(int,token.split('/'))) for token,score in scores.most_common(24)]


def blended_plan(root,notes,probs,offsets):
    """Pool all pitches in a block before selecting the strongest desk events."""
    import numpy as np
    from planner import DESKS

    rows = json.loads((root/'beat.json').read_text())
    by_tick = {}
    for i,(tick,end,q,v) in enumerate(notes):
        by_tick.setdefault(tick,[]).append(i)
    plan = []
    cache = {}
    for frame,(t,end,v,keys) in enumerate(frames(notes)):
        if frame >= 20000:
            raise ValueError('Too many expanded chord frames')
        if t in by_tick:
            indices = by_tick[t]
        key = tuple(keys)
        if key not in cache:
            cache[key] = rank(rows,keys)
        prior = {(dt,q,d):s for s,dt,q,d in cache[key]}
        pred = {}
        for i in indices:
            for j,d in zip(*np.where(probs[i] > .012)):
                dt,dq = offsets[j]
                q = notes[i][2]+dq
                _,lo,hi = p.INSTR[DESKS[d]]
                if lo <= q <= hi:
                    event = (dt,q,int(d))
                    pred[event] = max(pred.get(event,0),float(probs[i,j,d]))
        scores = sorted(((.8*pred.get(k,0)+.2*prior.get(k,0),k)
                         for k in pred.keys() | prior.keys()),reverse=True)
        count = 0
        for score,(dt,q,d) in scores:
            if t+dt >= end:
                continue
            if count >= 3 and score < .075:
                break
            plan.append((d,0,t+dt,end,q,v))
            count += 1
            if count == 10:
                break
    return sorted(plan,key=lambda n:n[2])


def decode(rows,notes,threshold):
    plan = []
    for t,end,v,keys in frames(notes):
        selected = []
        for score,dt,q,desk in rank(rows,keys):
            if t+dt>=end:
                continue
            if score < threshold and len(selected)>=3:
                break
            selected.append((desk,0,t+dt,end,q,v))
            if len(selected)==10:
                break
        plan.extend(selected)
    return sorted(plan,key=lambda n:n[2])


def evaluate(path,root):
    rows = json.loads((root/'beat.json').read_text())
    with (root/'manifest.csv').open() as f:
        cases = [(r['folder'],int(r['id'])) for r in csv.DictReader(f) if r['split']=='test']
    cases.extend(('imslp',i) for i in IMSLP)
    with archive(path) as z, (root/'beat.csv').open('w') as f:
        writer = csv.writer(f,lineterminator='\n')
        writer.writerow(['folder','id','threshold','precision','recall','f1','near_f1','change_f1'])
        for folder,i in cases:
            inputs,ref,warp,_,_ = load(z,folder,i,root/'anchors')
            notes = inputs[1][1]
            for threshold in (.025,.04,.06,.09):
                plan = decode(rows,notes,threshold)
                out = engine(root/'realize',notes,False,plan=plan)
                writer.writerow([folder,i,threshold,*p.metrics(p.score(ref,out,warp))])


if __name__ == '__main__':
    evaluate(sys.argv[1],Path(sys.argv[2]))
