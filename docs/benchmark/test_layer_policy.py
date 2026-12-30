import unittest

from layer_policy import LayerModel, add_layers, frames
from mood_eval import sounding_profile
from pilot import PPQ
from planner import DESKS


class LayerTests(unittest.TestCase):
    def test_sounding_density_counts_sustain_and_rests(self):
        notes = [(0, 300), (100, 200), (400, 500)]
        self.assertEqual(sounding_profile(notes), {0: .2, 1: .6, 2: .2})
        self.assertEqual(sounding_profile([(0, 10), (10, 20)]), {1: 1.})

    def test_context_changes_the_learned_budget(self):
        notes = [(0, 2*PPQ, 60, 80), (PPQ, 2*PPQ, 72, 90),
                 (2*PPQ, 3*PPQ, 72, 90)]
        opening, held, ending = frames(notes)
        self.assertEqual([opening.held, held.held, ending.held], [0, 1, 0])
        self.assertGreater(ending.phase, opening.phase)
        model = LayerModel()
        model.fit_piece('full', 'full', [(opening, (0, 0, None)), (held, (2, 1, None)),
                                        (ending, (1, 1, None))])
        model.fit_piece('airy', 'full', [(opening, (0, 0, None)), (ending, (0, 0, None))])
        full_end = model.predict('full', 'full', ending)
        self.assertGreater(full_end[0], model.predict('full', 'full', opening)[0])
        self.assertGreater(full_end[1], model.predict('airy', 'full', ending)[1])
        _, lead, bass = model.mood_mean('full', 'full')
        self.assertAlmostEqual(lead, 2/3)
        self.assertEqual(bass, 0)

    def test_optional_parts_release_and_airy_lead_stays_clear(self):
        class Decisions:
            def predict(self, mood, mode, frame):
                return (4 if frame.tick == 0 else 3), 1., 1.

        violin, cello = DESKS.index('Violin I'), DESKS.index('Cello')
        notes = [(0, 500, 50, 90), (0, 500, 72, 90), (PPQ, 500, 74, 90)]
        predictions = [(note, {}) for note in notes]
        primary = [(cello, 0, 0, 500, 50, 90), (violin, 0, 0, 500, 72, 90),
                   (violin, 0, PPQ, 500, 74, 90)]
        plan = add_layers(primary, predictions, 'full', 'full', Decisions())
        self.assertEqual([entry for entry in plan if not entry[1]], primary)
        copies = [entry for entry in plan if entry[1]]
        self.assertEqual({(start, end, q % 12) for _, _, start, end, q, _ in copies},
                         {(0, PPQ, 0), (0, PPQ, 2)})
        mood_only = add_layers(primary, predictions, 'full', 'full', Decisions(),
                               doubling_probabilities=(0., 1.))
        self.assertEqual([(start, end, q % 12) for _, layer, start, end, q, _ in mood_only if layer],
                         [(0, PPQ, 2)])

        class OpenBudget:
            def predict(self, mood, mode, frame):
                return 8, 1., 1.

        plan = add_layers(primary, predictions, 'airy', 'full', OpenBudget())
        self.assertFalse(any(layer and start == PPQ for _, layer, start, *_ in plan))


if __name__ == '__main__':
    unittest.main()
