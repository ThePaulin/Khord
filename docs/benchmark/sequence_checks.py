"""Run separately with the optional training dependencies installed."""
import unittest

import numpy as np

from sequence_eval import DESKS, OFFSETS, decode, features, network, predict


class TemporalTest(unittest.TestCase):
    def test_attack(self):
        notes = [(0,384,60,80)]
        scores = np.zeros((1,len(OFFSETS),len(DESKS)))
        desk = DESKS.index('Viola')
        scores[0,0,desk] = .4
        scores[0,OFFSETS.index((192,0)),desk] = .2
        self.assertEqual(len(decode(notes,'full',scores)),1)
        self.assertEqual([n[2] for n in decode(notes,'chords',scores)],[0,192])

    def test_full_blend(self):
        from planner import Model
        from sequence_eval import full_plan
        notes = [(0,384,60,80)]
        scores = np.zeros((1,len(OFFSETS),len(DESKS)))
        model = Model()
        model.process(notes,'full',labels={(0,60):{'Viola','Cello'}},warp=lambda t:t)
        plan = full_plan(model,notes,scores)
        self.assertEqual([n[1] for n in plan],[0,1])
        self.assertEqual({DESKS[n[0]] for n in plan},{'Cello','Viola'})

    def test_shapes(self):
        notes = [(0,384,60,80),(0,384,67,80)]
        self.assertEqual(features(notes,'full').shape,(2,26))
        scores = predict(network().eval(),notes,'full')
        self.assertEqual(scores.shape,(2,len(OFFSETS),len(DESKS)))


if __name__ == '__main__':
    unittest.main()
