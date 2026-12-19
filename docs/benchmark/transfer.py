"""Evaluate a frozen planner on additional LOP instrumentations."""
import csv
import sys
from pathlib import Path

import pilot as p
from planner import Model
from rotate import archive, load

# One reduction per orchestration. Omit vocal scores and unreadable tags.
IMSLP = (4, 15, 20, 34, 62, 67, 75, 87)


def main(path, directory):
    root = Path(directory)
    model = Model.load(root/'model.json')
    results = csv.writer(sys.stdout, lineterminator='\n')
    results.writerow(['id','mode','system','precision','recall','f1','near_f1','change_f1'])
    with archive(path) as z:
        for index in IMSLP:
            inputs, ref, warp, *_ = load(z, 'imslp', index, root/'anchors')
            for mode, notes in inputs:
                for system in ('planner', 'rhythm'):
                    out = model.generate(root/'realize', notes, mode, rhythm=system=='rhythm')
                    results.writerow([index, mode, system, *p.metrics(p.score(ref, out, warp))])


if __name__ == '__main__':
    main(*sys.argv[1:])
