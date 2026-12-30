"""Measure tracked section assignments and handoffs with and without phrase context."""
import argparse
from collections import Counter
import csv
from itertools import groupby
from pathlib import Path

from line_sections import LineModel, VARIANTS, make_plan, observe, observed_transition
from mood_motion import audit
import pilot as p
from planner import engine
from rotate import archive, load
from train import TEST
from transfer import IMSLP

METRICS = ('notes', 'aligned', 'section_hits', 'comparable', 'reference_switches',
           'predicted_switches', 'switch_hits', 'routed_switch_hits')


def average_precision(samples):
    positives = sum(actual for _, actual in samples)
    if not positives:
        return ''
    seen = hits = 0
    area = 0.
    for _, batch in groupby(sorted(samples, reverse=True), key=lambda row: row[0]):
        actual = [flag for _, flag in batch]
        found = sum(actual)
        seen += len(actual)
        hits += found
        area += found / positives * hits / seen
    return area


def score_assignments(observations, decisions):
    scores = {key: Counter() for key in ('all', 'melody', 'bass', 'inner')}
    confidence = {key: [] for key in scores}
    previous = {}
    for observation, (choices, probability) in zip(observations, decisions, strict=True):
        event = observation.event
        desk = choices[0][0]
        old, last_desk = previous.get(event.line, (None, None))
        for role in ('all', event.role):
            row = scores[role]
            row['notes'] += 1
            if observation.desks:
                row['aligned'] += 1
                row['section_hits'] += desk in observation.desks
            if observed_transition(old, observation):
                row['comparable'] += 1
                actual_switch = old.desks != observation.desks
                predicted_switch = last_desk != desk
                row['reference_switches'] += actual_switch
                row['predicted_switches'] += predicted_switch
                row['switch_hits'] += actual_switch and predicted_switch
                row['routed_switch_hits'] += (actual_switch and last_desk in old.desks
                                              and desk in observation.desks)
                if probability is not None:
                    confidence[role].append((probability, actual_switch))
        previous[event.line] = observation, desk
    return {role: (row, average_precision(confidence[role])) for role, row in scores.items()}


def piece(z, folder, index, anchors):
    inputs, reference, warp, labels, _ = load(z, folder, index, anchors)
    notes = inputs[0][1]
    return notes, reference, warp, list(observe(notes, labels, warp))


def fit(pieces, omit=None):
    model = LineModel()
    for work, excerpts in pieces.items():
        if work != omit:
            for _, _, _, observations in excerpts.values():
                model.fit(observations)
    return model


def assess(split, folder, index, work, model, excerpt, realize, scores, arranged):
    notes, reference, warp, observations = excerpt
    events = [o.event for o in observations]
    for variant in VARIANTS:
        decisions = list(model.predict(events, variant))
        for role, (metrics, ap) in score_assignments(observations, decisions).items():
            scores.writerow((split, folder, index, work, variant, role,
                             *(metrics[key] for key in METRICS), ap))
        plan = make_plan(events, (ranks for ranks, _ in decisions))
        rendered = engine(realize, notes, False, doubling=False, plan=plan)
        if len(rendered) != len(plan):
            raise ValueError((folder, index, variant, 'writer rejected a planned note'))
        audit(rendered)
        count, emitted, exact, near, *_ = p.score(reference, rendered, warp)
        arranged.writerow((split, folder, index, work, variant, len(notes),
                           emitted, count, exact, near))


def evaluate(path, root, output):
    output.mkdir(parents=True, exist_ok=True)
    anchors, realize = root/'anchors', root/'realize'
    training_folder = 'liszt_classical_archives'
    with archive(path) as z, (output/'assignments.csv').open('w') as stream, (
            output/'arrangements.csv').open('w') as rendered:
        scores = csv.writer(stream, lineterminator='\n')
        arranged = csv.writer(rendered, lineterminator='\n')
        scores.writerow(('split', 'folder', 'id', 'work', 'variant', 'role', *METRICS, 'handoff_ap'))
        arranged.writerow(('split', 'folder', 'id', 'work', 'variant',
                           'input_notes', 'rendered_notes', 'reference_notes', 'exact', 'near'))
        pieces = {
            work: {index: piece(z, training_folder, index, anchors) for index in indices}
            for work, indices in p.WORKS.items() if work != 3
        }
        for work, excerpts in pieces.items():
            model = fit(pieces, omit=work)
            for index, excerpt in excerpts.items():
                assess('heldout-symphony', training_folder, index, work, model, excerpt,
                       realize, scores, arranged)
            stream.flush()
            rendered.flush()
            print('held-out symphony', work, flush=True)

        model_path = output/'line-model.json'
        fit(pieces).save(model_path)
        model = LineModel.load(model_path)
        transfer = [('bouliane', index, composer) for index, composer in TEST.items()]
        transfer.extend(('hand_picked_Spotify', index, composer) for index, composer
                        in [(5, 'Dvorak'), (7, 'Mozart'), (13, 'Grieg')])
        for folder, index, composer in transfer:
            assess('transfer', folder, index, composer, model, piece(z, folder, index, anchors),
                   realize, scores, arranged)
            stream.flush()
            rendered.flush()
            print('transfer', folder, index, flush=True)
        for index in IMSLP:
            assess('imslp', 'imslp', index, '', model, piece(z, 'imslp', index, anchors),
                   realize, scores, arranged)
            stream.flush()
            rendered.flush()
            print('imslp', index, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('root', type=Path, help='Directory containing anchors and realize')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    evaluate(args.archive, args.root, args.output)
