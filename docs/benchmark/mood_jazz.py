"""Offline JazzSAMBA assignment trial using the published asynchronous splits."""
import argparse
import csv
from collections import defaultdict
from io import BytesIO
from itertools import accumulate
from pathlib import Path
from statistics import mean
from zipfile import ZipFile

import mido

from compare import piano_notes
import pilot as p
import planner

STEMS = {'bass': 'Double bass', 'trumpet': 'Trumpet',
         'saxophone_alto': 'Alto sax', 'saxophone_tenor': 'Tenor sax'}


def read_notes(midi):
    for track in midi.tracks:
        previous = 0
        for message, tick in zip(track, accumulate(message.time for message in track)):
            current = round(tick * p.PPQ / midi.ticks_per_beat)
            message.time = current - previous
            previous = current
    midi.ticks_per_beat = p.PPQ
    return piano_notes(midi)


def load(catalog_path, piano_path, stems_path):
    with ZipFile(catalog_path) as archive:
        songs = {int(row['song_id']): row['song_subdir_basename']
                 for row in csv.DictReader(archive.read('songs.csv').decode().splitlines())}
    with ZipFile(piano_path) as archive:
        piano = {member.split('/')[2]: read_notes(mido.MidiFile(file=BytesIO(archive.read(member))))
                 for member in archive.namelist()
                 if member.endswith('/preferred/piano.mid')}
        splits = {}
        for split in ('train', 'val', 'test'):
            rows = archive.read(f'async/splits/{split}.txt').decode().splitlines()
            splits[split] = [songs[int(row)] for row in rows if row and not row.startswith('#')]
    stems = defaultdict(list)
    with ZipFile(stems_path) as archive:
        for member in sorted(archive.namelist()):
            parts = member.split('/')
            if len(parts) != 5 or parts[3] != 'preferred' or not member.endswith('.mid'):
                continue
            instrument = STEMS[parts[-1].split('.')[0]]
            notes = read_notes(mido.MidiFile(file=BytesIO(archive.read(member))))
            stems[parts[2]].extend((*note, instrument) for note in notes)
    return piano, stems, splits


def reduce_stems(events):
    # Keep the bass and top two distinct pitches from each simultaneous attack.
    attacks = defaultdict(dict)
    for start, end, pitch, velocity, _ in events:
        pitches = attacks[start]
        pitches[pitch] = max(pitches.get(pitch, (0, 0)), (end, velocity))
    notes = []
    for start, pitches in sorted(attacks.items()):
        register = sorted(pitches)
        for pitch in register if len(register) <= 3 else [register[0], *register[-2:]]:
            end, velocity = pitches[pitch]
            notes.append((start, end, pitch, velocity))
    return notes


def score(model, notes, reference, desks):
    predictions = []
    model.process(notes, 'full', predictions=predictions)
    output = set()
    for (tick, _, pitch, _), votes in predictions:
        playable = [desk for desk in desks
                    if p.INSTR[planner.DESKS[desk]][1] <= pitch <= p.INSTR[planner.DESKS[desk]][2]]
        if playable:
            desk = max(playable, key=lambda i: (votes.get(i, 0), -i))
            output.add((round(tick / p.GRID), pitch, planner.DESKS[desk]))
    matched = len(output & reference)
    return len(output), matched, len(reference), 2 * matched / (len(output) + len(reference))


def evaluate(args):
    piano, stems, splits = load(args.catalog, args.piano, args.stems)
    baseline = planner.Model.load(args.baseline)
    # Prototype desks are local to this calibration. Use the same candidates
    # for the baseline and jazz fits, including the newly supported registers.
    planner.DESKS += ('Alto sax', 'Tenor sax')
    p.INSTR['Tenor sax'] = (66, 44, 81)
    desks = [planner.DESKS.index(name) for name in STEMS.values()]
    datasets = {}
    for split, names in splits.items():
        datasets[split] = []
        for name in names:
            if name not in stems:
                print('No transcribed stems:', name)
                continue
            notes = {'projection': reduce_stems(stems[name]), 'piano': piano[name]}
            labels = defaultdict(set)
            for tick, _, pitch, _, instrument in stems[name]:
                labels[round(tick / p.GRID), pitch].add(instrument)
            datasets[split].append((name, notes, labels))

    jazz = {key: planner.Model() for key in ('projection', 'piano')}
    for _, notes, labels in datasets['train']:
        for mode, model in jazz.items():
            model.process(notes[mode], 'full', labels=labels, warp=lambda tick: tick)

    scores = defaultdict(list)
    with args.output.open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['song', 'split', 'input', 'fit', 'predicted', 'matched', 'reference', 'f1'])
        for split in ('val', 'test'):
            for name, notes, labels in datasets[split]:
                reference = {(tick, pitch, instrument) for (tick, pitch), instruments in labels.items()
                             for instrument in instruments}
                for mode, fitted in jazz.items():
                    for label, model in [('classical', baseline), ('jazz', fitted)]:
                        result = score(model, notes[mode], reference, desks)
                        writer.writerow([name, split, mode, label, *result])
                        scores[split, mode, label].append(result[-1])
    for key, values in sorted(scores.items()):
        print(*key, len(values), f'{100 * mean(values):.2f}%')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('catalog', 'piano', 'stems', 'baseline', 'output'):
        parser.add_argument(name, type=Path)
    evaluate(parser.parse_args())
