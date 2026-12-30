import csv
import unittest

from mood import PALETTES, condition, descriptions
from mood_eval import HERE, HOLDOUT, INPUTS, WEIGHTS, centroid, classify, compare, profile
from pilot import PPQ
from planner import DESKS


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

    def test_joint_pitch_and_recent_desk_motion(self):
        def pitches(tick, motion):
            predictions = [
                ((0, 100, 65, 80), {(0, 65): 10}),
                ((tick, tick + 100, 66, 80), {(0, 78): 1.5, (0, 66): .6}),
            ]
            return [(DESKS[d], pitch) for d, _, _, _, pitch, _ in
                    condition(predictions, 'processional', DESKS, True, motion=motion)]

        self.assertEqual(pitches(PPQ, 0), [('Trumpet', 65), ('Trumpet', 78)])
        self.assertEqual(pitches(PPQ, .1), [('Trumpet', 65), ('Trumpet', 66)])
        self.assertEqual(pitches(PPQ + 1, .1), pitches(PPQ + 1, 0))
