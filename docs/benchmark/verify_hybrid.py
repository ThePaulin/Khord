"""Run both offline hybrid evaluations and check MIDI export and bounds."""
import csv
import sys
import tempfile
import unittest
from pathlib import Path
from statistics import mean

import fresh_eval
import hybrid_bound
import planner
import sequence_checks
import sequence_eval


def verify(path,root):
    suite = unittest.defaultTestLoader.loadTestsFromModule(sequence_checks)
    if not unittest.TextTestRunner().run(suite).wasSuccessful():
        raise SystemExit(1)
    sequence_eval.evaluate(path,root,hybrid=True)
    fresh_eval.main(path,root)
    scores = []
    for filename,n in [('hybrid.csv',48),('fresh.csv',20)]:
        with (root/filename).open() as f:
            rows = [r for r in csv.DictReader(f) if r.get('system','hybrid')=='hybrid']
        assert len(rows)==n
        scores.extend(float(r['f1']) for r in rows)
    print('Mean exact F1 over 68 inputs',mean(scores))
    print('Main split bounds')
    hybrid_bound.main(path,root)
    with tempfile.TemporaryDirectory(dir=root) as directory:
        source = Path(directory)/'input.mid'
        planner.p.export(source,[('Violin I',40,0,384,q,80) for q in (60,64,67)],[])
        for mode in ('full','chords'):
            out = Path(directory)/(mode+'.mid')
            sys.argv = ['planner.py',str(source),str(out),'--root',str(root),'--hybrid','--mode',mode]
            planner.main()
            assert out.stat().st_size>0


if __name__ == '__main__':
    verify(sys.argv[1],Path(sys.argv[2]))
