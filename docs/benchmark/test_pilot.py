import csv
import tempfile
import unittest
from pathlib import Path

from ballot import tally
from pilot import Planner, TEST, WORKS, chords, metrics, score


class PilotTest(unittest.TestCase):
    def test_work_split(self):
        with Path(__file__).with_name('pilot-results').joinpath('split.csv').open() as f:
            rows = list(csv.DictReader(f))
        self.assertEqual(sorted(int(r['id']) for r in rows),list(range(34)))
        for r in rows:
            w = int(r['work'])
            self.assertIn(int(r['id']),WORKS[w])
            self.assertEqual(r['split'],'test' if w in TEST else 'train')
            self.assertIn('beets3m' if w==3 else f'symphony_{w}_',r['reference'])

    def test_chord_only(self):
        first = [(0,384,p,90) for p in (60,64,67)]
        second = [(0,384,p,40) for p in (48,55,76)]
        self.assertEqual(chords(first),chords(second))
        self.assertEqual(chords(first),[(0,384,p,80) for p in (48,52,55)])

    def test_learns_sections_and_freezes(self):
        notes = [(0,384,60,90)]
        for name in ('Cello','Flute'):
            model = Planner()
            model.process(notes,'full',{(0,60):{name}},lambda t:t)
            frozen = repr(model.counts)
            self.assertEqual(model.process(notes,'full')[0][0],name)
            self.assertEqual(repr(model.counts),frozen)

    def test_metrics(self):
        ref = [(0,60,'Cello'),(384,72,'Flute')]
        out = [('Cello',42,0,384,60,70),('Flute',73,390,500,72,80)]
        self.assertEqual(metrics(score(ref,out,lambda t:t)),[.5,.5,.5,1,1])

    def test_blind_decoding(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            ballot = root/'test.csv'
            template = Path(__file__).with_name('ballot.csv').read_text()
            (root/'key.csv').write_text('work,mode,A,B\n'+''.join(
                f'{w},{m},adaptive,planner\n' for w in TEST for m in ('full','chords')))
            ballot.write_text(template)
            with self.assertRaises(ValueError):
                tally(root,[ballot])
            ballot.write_text(template.replace('\n,','\nexample,').replace(',,',',B,'))
            self.assertEqual(tally(root,[ballot])['1','full','planner'],1)
            with self.assertRaises(ValueError):
                tally(root,[ballot,ballot])


if __name__=='__main__':
    unittest.main()
