"""Compare frozen mood weights with joint desk/pitch scoring and desk continuity."""
import argparse
import csv
from collections import Counter
from itertools import groupby
from pathlib import Path

from mood import DESK_CAPACITY, PALETTES, condition
from mood_diversity import TRANSFER, pairs
from mood_eval import HOLDOUT, INPUTS, centroid, classify, profile, references
import pilot as p
from planner import DESKS, Model, engine
from rotate import archive


def audit(events):
    """Measure motion between distinct attacks and check the realized desk tracks."""
    intervals = Counter()
    for desk, track in groupby(sorted(events), key=lambda event: event[0]):
        _, low, high = p.INSTR[desk]
        capacity = DESK_CAPACITY[DESKS.index(desk)]
        held = {}
        previous_tick, previous_pitches = None, ()
        for tick, group in groupby(track, key=lambda event: event[2]):
            held = {pitch: end for pitch, end in held.items() if end > tick}
            pitches = []
            for _, _, _, end, pitch, velocity in group:
                if not (low <= pitch <= high and tick < end and 1 <= velocity <= 127):
                    raise ValueError((desk, tick, end, pitch, velocity))
                if pitch in held or len(held) >= capacity:
                    raise ValueError((desk, tick, pitch, held))
                held[pitch] = end
                pitches.append(pitch)
            if previous_tick is not None and tick - previous_tick <= p.PPQ:
                intervals.update(min(abs(q - old) for old in previous_pitches) for q in pitches)
            previous_tick, previous_pitches = tick, pitches
    return (intervals.total(), sum(q * n for q, n in intervals.items()),
            sum(intervals[q] for q in range(3)), sum(n for q, n in intervals.items() if q >= 12))


def evaluate(path, root, output):
    model = Model.load(root/'mood.json')
    variants = [('current', None), ('joint', 0), ('joint-motion', .1)]
    splits = {'development': INPUTS, 'validation': HOLDOUT, 'transfer': pairs(TRANSFER)}
    with archive(path) as z, output.open('w') as stream:
        centers = {key: centroid(group) for key, group in references(z).items()}
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['split', 'folder', 'id', 'mode', 'mood', 'variant', 'correct', 'overlap',
                         'coverage', 'transitions', 'semitones', 'within_whole_tone', 'octave_or_more'])
        for split, keys in splits.items():
            for folder, index in keys:
                piano = sorted(p.read(z, index, 'solo', folder)[0])
                for mode, source in [('full', piano), ('chords', p.chords(piano))]:
                    for light in (False, True):
                        voiced = engine(root/'realize', source, light) if mode == 'chords' else source
                        attacks = Counter((t, q % 12) for t, _, q, _ in voiced)
                        baseline, joint = [], []
                        model.process(voiced, mode, light, predictions=baseline)
                        model.process(voiced, mode, light, predictions=joint, joint=True)
                        for mood in PALETTES:
                            if (mood in ('chamber', 'thin')) != light:
                                continue
                            for label, motion in variants:
                                predictions = baseline if motion is None else joint
                                plan = condition(predictions, mood, DESKS, True, motion=motion)
                                events = engine(root/'realize', source, light, plan=plan)
                                if len(events) != len(plan):
                                    raise ValueError((folder, index, mood, label, len(events), len(plan)))
                                query = profile((t, q, name) for name, _, t, _, q, _ in events)
                                winner, scores = classify(query, centers)
                                realized = Counter((t, q % 12) for _, _, t, _, q, _ in events)
                                coverage = (attacks & realized).total() / attacks.total()
                                writer.writerow([split, folder, index, mode, mood, label,
                                                 int(winner == mood), scores[mood], coverage,
                                                 *audit(events)])
                stream.flush()
                print(split, folder, index, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('root', type=Path, help='Directory with mood.json and realize')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    evaluate(args.archive, args.root, args.output)
