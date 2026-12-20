"""Decode only completed ballots after listening."""
import csv
import sys
from collections import Counter
from pathlib import Path


def tally(root, paths):
    with (root/'key.csv').open() as f:
        key = {(r['work'], r['mode']):r for r in csv.DictReader(f)}
    if set(key) != {(w,m) for w in ('1','5') for m in ('full','chords')}:
        raise ValueError('Incomplete listening key')
    votes = Counter()
    seen = set()
    for path in paths:
        with open(path) as f:
            rows = list(csv.DictReader(f))
        if len(rows)!=len(key) or {(r['work'],r['mode']) for r in rows}!=set(key):
            raise ValueError('One vote required per work and input')
        listeners = {r['listener'].strip() for r in rows}
        if len(listeners)!=1 or '' in listeners or listeners & seen:
            raise ValueError('Use a distinct listener ID per ballot')
        seen.update(listeners)
        for r in rows:
            w,m,v = r['work'],r['mode'],r['vote'].strip()
            if v not in ('A','B','tie'):
                raise ValueError('Enter A, B or tie')
            votes[w,m,'tie' if v=='tie' else key[w,m][v]] += 1
    return votes


if __name__=='__main__':
    if len(sys.argv)<3:
        sys.exit('Usage: ballot.py run_directory completed.csv [...]')
    for case,count in sorted(tally(Path(sys.argv[1]),sys.argv[2:]).items()):
        print(*case,count)
