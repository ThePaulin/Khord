"""Fit learned layer decisions and evaluate duration-aware mood arrangements."""
import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path
from statistics import mean

from layer_policy import LayerModel, add_layers, frames
from mood import PALETTES, condition
from mood_diversity import TRANSFER, pairs
from mood_eval import (HERE, HOLDOUT, INPUTS, centroid, classify, compare, profile,
                       sounding_centroid, sounding_overlap, sounding_profile)
from mood_motion import audit
import pilot as p
from planner import DESKS, Model, engine
from rotate import archive


def sounding_at(notes, ticks):
    """Sweep the distinct probes and return the active intervals at each one."""
    ordered = iter(sorted(notes))
    pending = next(ordered, None)
    active = []
    for tick in sorted(set(ticks)):
        active = [note for note in active if note[1] > tick]
        while pending is not None and pending[0] <= tick:
            if pending[1] > tick:
                active.append(pending)
            pending = next(ordered, None)
        yield tick, active


def training_examples(voiced, reference, warp, mood):
    probes = [(frame, warp(frame.tick) + p.GRID//8) for frame in frames(voiced)]
    active_at = dict(sounding_at(reference, (tick for _, tick in probes)))
    examples = []
    for frame, tick in probes:
        active = active_at[tick]
        if not active:
            continue  # Unaligned portion of the excerpt or a reference rest.
        by_class = defaultdict(set)
        playable = defaultdict(set)
        for _, _, pitch, desk in active:
            by_class[pitch % 12].add((pitch, desk))
            if desk in PALETTES[mood]:
                playable[pitch % 12].add((pitch, desk))
        # Project the reference onto pitches supplied by the reduction and
        # the selected palette. Each source note can have one extra part.
        extra = sum(min(count, max(0, len(playable[pc])-count))
                    for pc, count in frame.pitch_classes.items())
        roles = []
        for note in (frame.lead, frame.bass):
            if note is None:
                roles.append(None)
            else:
                pc = note[2] % 12
                roles.append(int(len(by_class[pc]) > frame.pitch_classes[pc]))
        examples.append((frame, (extra, *roles)))
    return examples


def fit(data, omit=None):
    model = LayerModel()
    for key, (mood, modes) in data.items():
        if key != omit:
            for mode, examples in modes.items():
                model.fit_piece(mood, mode, examples)
    return model


def validate_predictions(data, output):
    """Compare cross-fitted predictions to a per-mood mean on the same works."""
    folds = {}
    with output.open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('folder', 'id', 'mode', 'mood', 'variant', 'voice_mae',
                         'lead_brier', 'bass_brier', 'frames', 'lead_frames', 'bass_frames'))
        for key, (mood, modes) in data.items():
            model = fit(data, omit=key)
            folds[key] = model
            for mode, examples in modes.items():
                unconditional = model.mood_mean(mood, mode)
                for variant in ('mood-mean', 'context'):
                    errors = [[], [], []]
                    for frame, targets in examples:
                        estimates = (model.predict(mood, mode, frame)
                                     if variant == 'context' else
                                     [frame.held + frame.attacks + unconditional[0], *unconditional[1:]])
                        for i, (target, estimate) in enumerate(zip(targets, estimates)):
                            if target is not None:
                                if i == 0:
                                    target += frame.held + frame.attacks
                                delta = abs(target-estimate)
                                errors[i].append(delta if i == 0 else delta**2)
                    writer.writerow((*key, mode, mood, variant,
                                     *(mean(e) if e else '' for e in errors), *(len(e) for e in errors)))
    return folds


def layer_variants(root, source, mood, predictions, mode, model):
    primary = condition(predictions, mood, DESKS, False)
    variants = [
        ('fixed', condition(predictions, mood, DESKS, True)),
        ('learned', add_layers(primary, predictions, mood, mode, model)),
    ]
    if mode == 'full':
        _, lead, bass = model.mood_mean(mood, mode)
        variants.append(('mood-only-doubling', add_layers(
            primary, predictions, mood, mode, model, doubling_probabilities=(lead, bass))))
    for label, plan in variants:
        light = mood in ('chamber', 'thin')
        events = engine(root/'realize', source, light, plan=plan)
        audit(events)
        if len(events) != len(plan):
            raise ValueError((mode, mood, label, 'writer dropped notes'))
        spans = [(t, end, q, name) for name, _, t, end, q, _ in events]
        yield label, spans, sum(event[1] != 0 for event in plan)


def validate_arrangements(paired, folds, instrument_model, root, output):
    with output.open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(('folder', 'id', 'mode', 'mood', 'variant', 'attack_density',
                         'sounding_density', 'extra'))
        for key, (mood, modes, ref) in paired.items():
            light = mood in ('chamber', 'thin')
            held = sounding_profile(ref)
            attacks = profile((t, q, name) for t, _, q, name in ref)
            for mode, source, voiced in modes:
                predictions = []
                instrument_model.process(voiced, mode, light, predictions=predictions)
                for label, spans, extra in layer_variants(
                        root, source, mood, predictions, mode, folds[key]):
                    query = profile((t, q, name) for t, _, q, name in spans)
                    writer.writerow((*key, mode, mood, label, compare(query, attacks)['density'],
                                     sounding_overlap(spans, held), extra))


def texture(voiced, realized):
    source_frames = {frame.tick: frame for frame in frames(voiced)}
    span = defaultdict(list)
    exposed = lead_probes = 0
    for tick, notes in sounding_at(realized, source_frames):
        frame = source_frames[tick]
        span[frame.phase].append(len(notes))
        if frame.lead:
            lead_probes += 1
            leads = [q for start, _, q, _ in notes if start == tick and q%12 == frame.lead[2]%12]
            if len(leads) == 1 and any(start < tick and q < leads[0] for start, _, q, _ in notes):
                exposed += 1
    return (exposed, lead_probes, *(mean(span[i]) if span[i] else '' for i in range(4)))


def run(path, root, output):
    output.mkdir(parents=True, exist_ok=True)
    instrument_model = Model.load(root/'mood.json')
    dataset, paired = {}, {}
    attack_groups, held_groups = defaultdict(list), defaultdict(list)
    with archive(path) as z:
        with (HERE/'mood-references.csv').open() as stream:
            for row in csv.DictReader(stream):
                folder, index, mood = row['folder'], int(row['id']), row['mood']
                piano = p.read(z, index, 'solo', folder, clip_ends=True)[0]
                ref = p.read(z, index, 'orch', folder, durations=True, clip_ends=True)[0]
                attacks = [(start, pitch, name) for start, _, pitch, name in ref]
                attack_groups[mood].append(profile(attacks))
                held_groups[mood].append(sounding_profile(ref))
                warp, _ = p.align(piano, attacks, root/'anchors')
                light = mood in ('chamber', 'thin')
                chords = p.chords(piano)
                voiced = engine(root/'realize', chords, light)
                modes = [('full', piano, piano), ('chords', chords, voiced)]
                paired[folder, index] = mood, modes, ref
                dataset[folder, index] = (mood, {
                    mode: training_examples(notes, ref, warp, mood)
                    for mode, _, notes in modes
                })
        folds = validate_predictions(dataset, output/'heldout-prediction.csv')
        validate_arrangements(paired, folds, instrument_model, root, output/'heldout-arrangements.csv')
        model = fit(dataset)
        model.save(output/'layers.json')
        centers = {key: centroid(group) for key, group in attack_groups.items()}
        held_centers = {key: sounding_centroid(group) for key, group in held_groups.items()}
        splits = {'development': INPUTS, 'validation': HOLDOUT, 'transfer': pairs(TRANSFER)}
        with (output/'arrangements.csv').open('w') as stream:
            writer = csv.writer(stream, lineterminator='\n')
            writer.writerow(('split', 'folder', 'id', 'mode', 'mood', 'variant', 'correct',
                             'attack_density', 'sounding_density', 'coverage', 'extra', 'lead_exposed',
                             'lead_probes', 'opening_voices', 'early_voices', 'late_voices', 'ending_voices'))
            for split, keys in splits.items():
                for folder, index in keys:
                    piano = sorted(p.read(z, index, 'solo', folder)[0])
                    for mode, source in [('full', piano), ('chords', p.chords(piano))]:
                        for light in (False, True):
                            voiced = engine(root/'realize', source, light) if mode == 'chords' else source
                            attacks = Counter((t, q % 12) for t, _, q, _ in voiced)
                            predictions = []
                            instrument_model.process(voiced, mode, light, predictions=predictions)
                            for mood in PALETTES:
                                if (mood in ('chamber', 'thin')) != light:
                                    continue
                                for label, spans, extra in layer_variants(
                                        root, source, mood, predictions, mode, model):
                                    query = profile((t, q, name) for t, _, q, name in spans)
                                    winner, _ = classify(query, centers)
                                    realized = Counter((t, q % 12) for t, _, q, _ in spans)
                                    writer.writerow((split, folder, index, mode, mood, label, int(winner==mood),
                                                     compare(query, centers[mood])['density'],
                                                     sounding_overlap(spans, held_centers[mood]),
                                                     (attacks & realized).total() / attacks.total(),
                                                     extra, *texture(voiced, spans)))
                    stream.flush()
                    print(split, folder, index, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('root', type=Path, help='Directory with mood.json, realize and anchors')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    run(args.archive, args.root, args.output)
