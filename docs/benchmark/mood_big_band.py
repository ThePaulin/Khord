"""Offline instrument assignment on five RWC big-band MIDI files."""
import argparse
from collections import defaultdict
from pathlib import Path
from statistics import mean

import mido

from mood_jazz import read_notes, reduce_stems, score
import pilot as p
import planner

TRAIN = ('J038', 'J039')
TEST = ('G028', 'G029', 'G030')
OCTET = ('J026', 'J027', 'J028', 'J029', 'J030')
TRACKS = {
    'PIANO': 'Piano', 'PF': 'Piano', 'AP': 'Piano', 'BASS': 'Double bass',
    'A.S': 'Alto sax', 'T.S': 'Tenor sax', 'B.S': 'Baritone sax',
    'AS.': 'Alto sax', 'TS.': 'Tenor sax', 'BS.': 'Baritone sax', 'BAR. SAX': 'Baritone sax',
    'TP ': 'Trumpet', 'TRP': 'Trumpet', 'TRUMPET': 'Trumpet',
    'TB ': 'Trombone', 'TRB': 'Trombone', 'TROMBONE': 'Trombone',
    'CLARINET': 'Clarinet', 'FLUTE': 'Flute',
}


def read_chart(path):
    midi = mido.MidiFile(path)
    parts = defaultdict(list)
    for track in midi.tracks:
        name = track.name.strip().upper()
        role = next((label for prefix, label in TRACKS.items() if name.startswith(prefix)), None)
        if role is None:
            continue
        part = mido.MidiFile(ticks_per_beat=midi.ticks_per_beat)
        part.tracks.append(track)
        parts[role].extend(read_notes(part))

    events = [(*note, role) for role, notes in parts.items() if role != 'Piano' for note in notes]
    if not parts['Piano'] or not events:
        raise ValueError(f'{path} needs both piano and band parts')
    targets = defaultdict(set)
    for tick, _, pitch, _, desk in events:
        targets[round(tick / p.GRID), pitch].add(desk)
    return {'piano': sorted(parts['Piano']), 'projection': reduce_stems(events)}, targets


def nearby_labels(piano, targets, tolerance, octaves):
    projected = {}
    for start, _, pitch, _ in piano:
        tick = round(start / p.GRID)
        pitches = (pitch, pitch - 12, pitch + 12) if octaves else (pitch,)
        for offset in range(tolerance + 1):
            names = {role for time in {tick - offset, tick + offset} for q in pitches
                     for role in targets.get((time, q), ())}
            if names:
                projected[tick, pitch] = names
                break
    return projected


def evaluate(directory, weights, test, tolerance=0, octaves=False):
    baseline = planner.Model.load(weights)
    planner.DESKS += ('Alto sax', 'Tenor sax', 'Baritone sax')
    p.INSTR.update({'Tenor sax': (66, 44, 81), 'Baritone sax': (67, 36, 69)})
    desks = [planner.DESKS.index(role) for role in dict.fromkeys(TRACKS.values()) if role != 'Piano']
    models = {mode: planner.Model() for mode in ('piano', 'projection')}
    for key in TRAIN:
        notes, targets = read_chart(directory/f'RM-{key}.MID')
        for mode, model in models.items():
            labels = targets
            if mode == 'piano' and (tolerance or octaves):
                labels = nearby_labels(notes[mode], targets, tolerance, octaves)
            model.process(notes[mode], 'full', labels=labels, warp=lambda tick: tick)

    results = defaultdict(list)
    for key in test:
        notes, targets = read_chart(directory/f'RM-{key}.MID')
        reference = {(tick, pitch, role) for (tick, pitch), roles in targets.items() for role in roles}
        for mode, fit in models.items():
            for name, model in [('Beethoven', baseline), ('big band', fit)]:
                f1 = score(model, notes[mode], reference, desks)[-1]
                results[mode, name].append(f1)
                print(key, mode, name, f'{100 * f1:.2f}%')
    for key, values in results.items():
        print('mean', *key, f'{100 * mean(values):.2f}%')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('midi_directory', type=Path)
    parser.add_argument('beethoven_model', type=Path)
    parser.add_argument('--octet', action='store_true', help='Test transfer from HH Band to YOU Band')
    parser.add_argument('--timing-tolerance', type=int, choices=range(3), default=0)
    parser.add_argument('--octave-matches', action='store_true')
    args = parser.parse_args()
    evaluate(args.midi_directory, args.beethoven_model, OCTET if args.octet else TEST,
             args.timing_tolerance, args.octave_matches)
