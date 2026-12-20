import csv
import unittest

from mood import PALETTES, descriptions
from mood_eval import HERE, HOLDOUT, INPUTS, WEIGHTS, centroid, classify, compare, profile


class PromptTests(unittest.TestCase):
    def test_independent_sets(self):
        with (HERE/'mood-references.csv').open() as f:
            rows = list(csv.DictReader(f))
        keys = {(r['folder'],int(r['id'])) for r in rows}
        self.assertEqual(len(keys),len(rows))
        self.assertFalse(keys.intersection(INPUTS+HOLDOUT))
        self.assertFalse(set(INPUTS).intersection(HOLDOUT))
        self.assertEqual({r['mood'] for r in rows},set(PALETTES))
        self.assertTrue(set(PALETTES).issubset(descriptions()))
        for label in PALETTES:
            self.assertGreaterEqual(sum(r['mood']==label for r in rows),3)

    def test_features(self):
        a = profile([(0,60,'Viola'),(0,72,'Violin I')])
        b = profile([(768,60,'Viola'),(768,72,'Violin I')])
        c = profile([(0,44,'Cello'),(0,48,'Bassoon')])
        self.assertEqual(a,b)
        self.assertEqual(a['doubling'],{True:1})
        self.assertAlmostEqual(sum(WEIGHTS.values()),1)
        self.assertEqual(classify(a,{'a':a,'c':c})[0],'a')
        self.assertEqual(classify(a,{'a':a,'b':b})[0],'tie')
        for key in ('register','spacing','span','doubling','instruments'):
            self.assertLess(compare(a,c)[key],1)

    def test_equal_work_weight(self):
        a = profile([(0,60,'Viola')])
        b = profile([(i*384,70,'Trumpet') for i in range(100)])
        self.assertEqual(centroid([a,b])['instruments'],{'Viola':.5,'Trumpet':.5})
