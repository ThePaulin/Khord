"""Optimistic exact F1 if every attack at a source onset were recovered."""
import csv
import sys
from pathlib import Path
from statistics import mean

from planner import engine, rhythm_plan
import pilot as p
from rotate import archive, load


def bound(notes, ref, warp):
    available = {warp(t) for t, *_ in notes}
    hits = sum(t in available for t, *_ in ref)
    # Even a perfect decoder must emit at least one event per match.
    return 2 * hits / (len(ref) + hits)


def first_hybrid_bound(notes, ref, warp, mode):
    if mode == 'full':
        plan = rhythm_plan([(0,0,t,e,q,v) for t,e,q,v in notes],repeat=False)
        # Allow all octaves to account for the desk writer folding pitches.
        possible = {(warp(t),q%12) for _,_,t,e,q,v in plan}
    else:
        possible = {(warp(t+dt),q%12) for t,e,q,v in notes
                    for dt in (0,p.PPQ//2) if t+dt < e}
    hits = sum((t,q%12) in possible for t,q,_ in ref)
    return 2*hits/(len(ref)+hits)


def main(path, directory):
    root = Path(directory)
    values = {'full': [], 'chords': []}
    hybrid = {'full': [], 'chords': []}
    with archive(path) as z, (root/'manifest.csv').open() as stream:
        for row in csv.DictReader(stream):
            if row['split'] != 'test':
                continue
            inputs, ref, warp, *_ = load(z, row['folder'], int(row['id']), root/'anchors')
            for mode, notes in inputs:
                hybrid[mode].append(first_hybrid_bound(notes,ref,warp,mode))
                if mode == 'chords':
                    notes = engine(root/'realize', notes, False)
                values[mode].append(bound(notes, ref, warp))
    for mode, scores in values.items():
        print(mode, len(scores), mean(scores))
    print('first hybrid bounds',mean(hybrid['full']),mean(hybrid['chords']),mean(hybrid['full']+hybrid['chords']))
    print('overall', mean(values['full'] + values['chords']))


if __name__ == '__main__':
    main(*sys.argv[1:])
