"""Validate the Airy piano octave pass on original, voice-labelled MIDI fixtures."""
import argparse
from collections import Counter, defaultdict
import csv
from io import BytesIO
from pathlib import Path
import subprocess

import mido
from pilot import PPQ
from voice_lines import track


def fixtures():
    melody = (72, 74, 77, 76, 74, 72, 71, 72, 74, 77, 79, 77, 76, 74, 72, 71)
    answer = (65, 67, 69, 72, 76, 79, 81, 79, 77, 76, 74, 71, 69, 67, 65, 67)
    for kind in ('dense', 'crossed', 'staggered-crossing', 'lead-exchange', 'over-capacity'):
        for shift in (-5, -1, 3, 7):
            voices = defaultdict(list)
            lead = []
            for i in range(48):
                t = i * 192 + (0, 7, -5, 11)[i % 4]
                if i % 4 == 0:
                    root = (41, 43, 45, 40)[(i // 4) % 4]
                    offsets = (0, 7, 12, 16, 19, 22, 24, 27, 30, 33, 36, 39, 42, 45)
                    count = len(offsets) if kind == 'over-capacity' and i < 24 else 7
                    for j, step in enumerate(offsets[:count]):
                        onset = t - j % 3 * 9 + 24
                        voices[f'Backing {j + 1}'].append(
                            (onset, onset + 510 + j * 17, root + step + shift, 46 + j))
                pitch = melody[i % 16]
                other = answer[i % 16]
                if kind in ('dense', 'over-capacity'):
                    other -= 17
                if kind == 'lead-exchange' and (i // 8) % 2:
                    pitch, other = other, pitch
                onset = t + 36
                # The melody can be quieter than the competing voice.
                a = (onset, onset + 152, pitch + shift, 67 if i % 2 else 79)
                delay = 55 if kind == 'staggered-crossing' else 0
                b = (onset + delay, onset + delay + 127, other + shift, 84)
                takes_lead = kind == 'lead-exchange' and (i // 8) % 2
                voices['Piano line A'].append(b if takes_lead else a)
                voices['Piano line B'].append(a if takes_lead else b)
                lead.append(a)
                if i % 2:
                    voices['Moving inner'].append((t + 98, t + 181, 56 + i % 6 + shift, 62))
            yield kind, shift, voices, lead


def midi_notes(stream, voices):
    """Round-trip the named piano tracks through an actual type-1 MIDI file."""
    midi = mido.MidiFile(type=1, ticks_per_beat=PPQ)
    for name, line in voices.items():
        part = midi.add_track(name)
        previous = 0
        events = [(t, q, v) for t, _, q, v in line]
        events.extend((end, q, 0) for _, end, q, _ in line)
        for tick, pitch, velocity in sorted(events):
            part.append(mido.Message('note_on', note=pitch, velocity=velocity, time=tick - previous))
            previous = tick
    midi.save(file=stream)
    stream.seek(0)
    notes = []
    for part in mido.MidiFile(file=stream).tracks:
        tick, held = 0, {}
        for message in part:
            tick += message.time
            if message.type == 'note_on':
                if message.velocity:
                    assert message.note not in held
                    held[message.note] = tick, message.velocity
                else:
                    start, velocity = held.pop(message.note)
                    notes.append((start, tick, message.note, velocity))
        assert not held
    assert Counter(notes) == Counter(note for line in voices.values() for note in line)
    return sorted(notes)


def note_key(note):
    start, end, pitch, velocity = note
    return start, end, pitch % 12, velocity


def render(binary, notes):
    payload = f'5 0 1 0 {PPQ}\n' + ''.join('%d %d %d %d\n' % note for note in notes)
    omitted, *rows = subprocess.check_output([binary, 'balance'], input=payload, text=True).splitlines()
    events = {}
    for name, _, *fields in csv.reader(rows):
        start, end, pitch, velocity, slot, low, high = map(int, fields)
        key = note_key((start, end, pitch, velocity))
        assert key not in events
        events[key] = (name, pitch, slot, low, high)
    return int(omitted), events


def write_phrase(events, phrase):
    """The same target and contour costs as the original Airy prototype."""
    states = {None: (0, 0, ())}
    for note in phrase:
        name, base, _, low, high = events[note_key(note)]
        target = base + 12 if name == 'Flute' and 68 <= base <= high - 12 else base
        source = note[2]
        states = {
            pitch - source: min(
                (cost + abs(pitch - target) + (3 * abs(pitch - source - old) if old is not None else 0),
                 edits + (pitch != base), trail + (pitch,))
                for old, (cost, edits, trail) in states.items())
            for pitch in range(low + (source - low) % 12, high + 1, 12)
        }
    for note, pitch in zip(phrase, min(states.values())[2], strict=True):
        key = note_key(note)
        name, _, slot, low, high = events[key]
        events[key] = name, pitch, slot, low, high


def optimize(baseline, lines):
    events = baseline.copy()
    for line in lines:
        phrase = []
        for note in line:
            present = note_key(note) in events
            if phrase and (not present or note[0] - phrase[-1][1] >= PPQ):
                write_phrase(events, phrase)
                phrase = []
            if present:
                phrase.append(note)
        if phrase:
            write_phrase(events, phrase)
    return events


def audit(events, baseline, lead):
    assert events.keys() == baseline.keys()
    release = {}
    voices = defaultdict(list)
    for key, (instrument, pitch, slot, low, high) in sorted(events.items()):
        start, end, pitch_class, velocity = key
        assert (instrument, slot, low, high) == (baseline[key][0], *baseline[key][2:])
        assert release.get(slot, 0) <= start < end and low <= pitch <= high
        assert pitch % 12 == pitch_class and 1 <= velocity <= 127
        release[slot] = end
        voices[f'{instrument} {slot}'].append((start, end, pitch, velocity))
    assert {note_key(note) for note in midi_notes(BytesIO(), voices)} == baseline.keys()
    flute = [pitch for name, pitch, *_ in events.values() if name == 'Flute']
    stats = Counter(flute_attacks=len(flute), flute_pitch_sum=sum(flute),
                    flute_at_or_above_80=sum(pitch >= 80 for pitch in flute))
    for a, b in zip(lead, lead[1:]):
        previous, following = events.get(note_key(a)), events.get(note_key(b))
        if previous is None or following is None or b[0] - a[1] >= PPQ:
            continue
        interval = following[1] - previous[1]
        stats['lead_links'] += 1
        stats['lead_octave_leaps'] += abs(interval) >= 12
        if previous[0] != following[0]:
            stats['handoffs'] += 1
            stats['handoff_octave_leaps'] += abs(interval) >= 12
            stats['handoff_contour_errors'] += interval != b[2] - a[2]
    return stats


def measure(binary, output):
    for kind, shift, voices, lead in fixtures():
        with (output / f'{kind}-{shift:+d}.mid').open('w+b') as stream:
            notes = midi_notes(stream, voices)
        keys = {note_key(note) for note in notes}
        assert len(keys) == len(notes)
        omitted, baseline = render(binary, notes)
        assert baseline.keys() <= keys and omitted == len(keys) - len(baseline)
        lines = defaultdict(list)
        for attack in track(notes):
            if attack.role == 'melody':
                lines[attack.line].append(attack.note)
        inferred = {note for line in lines.values() for note in line}
        labelled = set(lead)
        competing = [note for voice in ('Piano line A', 'Piano line B')
                     for note in voices[voice] if note not in labelled]
        crossings = sum(any(t < end and start < e and q > pitch for t, e, q, _ in competing)
                        for start, end, pitch, _ in lead)
        edges = [(start, 1) for start, *_ in notes] + [(end, -1) for _, end, *_ in notes]
        sounding = peak = 0
        for _, change in sorted(edges):
            sounding += change
            peak = max(peak, sounding)
        source = dict(source_attacks=len(notes), omitted=omitted, lead_attacks=len(lead),
                      peak_sounding=peak, lead_below_competing_voice=crossings,
                      lead_omitted=sum(note_key(note) not in baseline for note in lead),
                      inferred_attacks=len(inferred), inferred_true=len(inferred & labelled),
                      inferred_omitted=sum(note_key(note) not in baseline for note in inferred))
        for name, events in (('native', baseline),
                             ('inferred', optimize(baseline, lines.values())),
                             ('labelled', optimize(baseline, (lead,)))):
            stats = audit(events, baseline, lead)
            yield dict(fixture=kind, shift=shift, variant=name, **source, **stats)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('native', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    rows = list(measure(args.native.resolve(), args.output))
    columns = dict.fromkeys(key for row in rows for key in row)
    with (args.output / 'scores.csv').open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=columns, lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


if __name__ == '__main__':
    main()
