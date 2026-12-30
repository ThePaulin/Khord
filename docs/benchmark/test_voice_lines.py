import unittest
from dataclasses import replace
from pathlib import Path
from tempfile import TemporaryDirectory

from line_eval import score_assignments
from line_sections import LineModel, Observation, observed_transition
from planner import DESKS
from voice_lines import track


class VoiceLineTests(unittest.TestCase):
    def test_staggered_lines_keep_held_notes_and_restart_after_a_rest(self):
        notes = [(0, 700, 43, 80), (0, 192, 60, 80), (0, 96, 79, 80),
                 (96, 192, 81, 80), (192, 384, 62, 80), (192, 288, 82, 80),
                 (288, 380, 84, 80), (1600, 1700, 79, 80)]
        events = {event.note[2]: event for event in track(notes[:-1])}
        self.assertEqual(events[43].role, 'bass')
        self.assertEqual(events[60].line, events[62].line)
        self.assertEqual(events[62].role, 'inner')
        self.assertEqual(len({events[q].line for q in (79, 81, 82, 84)}), 1)
        self.assertEqual(events[84].role, 'melody')
        self.assertNotEqual(track(notes)[-1].line, events[79].line)

    def test_dense_repeated_notes_remain_on_distinct_eligible_lines(self):
        notes = [(0, 100, 60, 80)] * 260 + [(100, 200, 61, 80)] * 260
        events = track(notes)
        self.assertEqual(len(events), 520)
        self.assertEqual(len({event.line for event in events}), 260)
        self.assertEqual(len({event.line for event in events[260:]}), 260)

    def test_phrase_scoring_and_checkpoint_round_trip(self):
        entry = track([(0, 90, 72, 80)])[0]
        ending = replace(entry, phase=3)
        flute, violin = DESKS.index('Flute'), DESKS.index('Violin I')
        model = LineModel()
        for _ in range(30):
            model.fit([Observation(entry, 0, (flute,))])
            model.fit([Observation(ending, 0, (violin,))])
        self.assertEqual(list(model.predict([entry], 'attack')), list(model.predict([ending], 'attack')))
        self.assertEqual(next(model.predict([entry]))[0][0][0], flute)
        self.assertEqual(next(model.predict([ending]))[0][0][0], violin)
        with TemporaryDirectory() as directory:
            path = Path(directory)/'model.json'
            model.save(path)
            self.assertEqual(list(LineModel.load(path).predict([entry, ending])),
                             list(model.predict([entry, ending])))

    def test_handoff_scoring_does_not_bridge_ambiguous_attacks(self):
        a, b, c, d = track([(i*100, i*100+80, 72, 80) for i in range(4)])
        labels = [Observation(a, 0, (4,)), Observation(b, 1, (4, 9)),
                  Observation(c, 2, (4,)), Observation(d, 3, (9,))]
        self.assertFalse(observed_transition(labels[0], labels[1]))
        self.assertFalse(observed_transition(labels[1], labels[2]))
        decisions = [([(desk, 72)], .5) for desk in (4, 9, 4, 9)]
        scores, ap = score_assignments(labels, decisions)['all']
        self.assertEqual(scores['comparable'], 1)
        self.assertEqual(scores['routed_switch_hits'], 1)
        self.assertEqual(ap, 1.)

    def test_handoff_probability_uses_phrase_position(self):
        entry, same = track([(0, 90, 72, 80), (100, 190, 74, 80)])
        changed = replace(same, phase=3)
        violin, flute = DESKS.index('Violin I'), DESKS.index('Flute')
        model = LineModel()
        for _ in range(60):
            model.fit([Observation(entry, 0, (violin,)), Observation(same, 1, (violin,))])
            model.fit([Observation(entry, 0, (violin,)), Observation(changed, 1, (flute,))])
        _, event_probability = list(model.predict([entry, same], 'line'))[-1]
        _, closing_probability = list(model.predict([entry, changed], 'line'))[-1]
        self.assertEqual(event_probability, closing_probability)
        _, event_probability = list(model.predict([entry, same], 'phrase'))[-1]
        _, closing_probability = list(model.predict([entry, changed], 'phrase'))[-1]
        self.assertGreater(closing_probability, event_probability)
