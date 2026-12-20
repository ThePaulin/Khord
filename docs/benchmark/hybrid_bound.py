"""Optimistic ceiling for the current hybrid, ignoring simultaneous desk limits."""
import csv
import json
import sys
from pathlib import Path
from statistics import mean

from beat_eval import rank
from beat_model import frames
from planner import DESKS
from intervals import proposals
from direct_eval import predict
from timing import retime
from rotate import archive, load
import pilot as p


def ceiling(notes,ref,warp,mode,rows,timing,intervals,root):
    # Admit every playable octave and desk for each source pitch class.
    if mode == 'full':
        from brass import specialist
        plan = specialist(root,notes) or retime(timing,notes,[(0,0,*n) for n in notes])
        possible = {(warp(t),q%12) for _,_,t,e,q,v in plan}
    else:
        possible = {(warp(t+dt),q%12) for t,e,q,v in notes
                    for dt in (0,p.PPQ//2) if t+dt < e}
        cache = {}
        for t,end,v,keys in frames(notes):
            key = tuple(keys)
            if key not in cache:
                cache[key] = rank(rows,keys)
            possible.update((warp(t+dt),q%12) for _,dt,q,d in cache[key] if t+dt<end)
        possible.update((warp(t),q%12) for score,(_,_,t,_,q,_) in
                        proposals(intervals,notes,mode) if score >= .08)
        possible.update((warp(t),q%12) for score,(_,_,t,_,q,_) in
                        predict(root,notes,mode) if score >= .12)
    hits = sum((t,q%12) in possible and name in DESKS and
               p.INSTR[name][1]<=q<=p.INSTR[name][2] for t,q,name in ref)
    return 2*hits/(len(ref)+hits)


def main(path,root):
    rows = json.loads((root/'beat.json').read_text())
    timing = json.loads((root/'timing.json').read_text())
    intervals = json.loads((root/'intervals.json').read_text())
    values = {'full':[], 'chords':[]}
    with archive(path) as z, (root/'manifest.csv').open() as f:
        for r in csv.DictReader(f):
            if r['split']=='test':
                inputs,ref,warp,_,_ = load(z,r['folder'],int(r['id']),root/'anchors')
                for mode,notes in inputs:
                    values[mode].append(ceiling(notes,ref,warp,mode,rows,timing,intervals,root))
    print(mean(values['full']),mean(values['chords']),mean(values['full']+values['chords']))


if __name__ == '__main__':
    main(sys.argv[1],Path(sys.argv[2]))
