"""Offline comparison of Khord's listening examples with two user-supplied MIDIs.

Optional analysis only. Requires mido 1.3.3. See the accompanying README.
"""
import argparse
from collections import defaultdict, deque
from fractions import Fraction
from hashlib import sha256
from pathlib import Path
from statistics import median

import mido

# Galimberti's two independent sequences use different layouts. Identify
# sections by staff rather than GM program (several patches are shared).
LAYOUTS = {
    1: ["", "Piccolo", "Flute", "Oboe", "English horn", "Clarinet", "Bass clarinet",
        "Bassoon", "Contrabassoon", "French horn", "Trumpet", "Trombone", "Trombone"]
       + ["Other"] * 9,
    2: ["", "Flute", "Oboe", "English horn", "Clarinet", "Bass clarinet",
        "Clarinet", "Bass clarinet", "Bassoon", "Bassoon", "Contrabassoon",
        "French horn", "Saxophone"],
}
STRINGS = ["Violin I", "Violin II", "Viola", "Cello", "Double bass"]
HASHES = {
    1: "ec22a8983d62f19b4e2a6b1086dd0fff5b7d70d74d1e926f8d4b070b46dc3075",
    2: "965fde0c54f5c6437195ff82e114c59e3ce05c615a91c60489db609c1c4bb9fc",
}


def read(path, movement, reference=False):
    if reference and sha256(path.read_bytes()).hexdigest() != HASHES[movement]:
        raise ValueError(f"Unknown track layout in {path}. Use the documented edition.")
    midi = mido.MidiFile(path)
    tracks = LAYOUTS[movement] + STRINGS
    events = defaultdict(list)
    for index, track in enumerate(midi.tracks):
        if reference:
            instrument = tracks[index] if index < len(tracks) else "Other"
        else:
            instrument = track.name.split(" - ")[0]
            if instrument.rsplit(" ", 1)[-1].isdigit():
                instrument = instrument.rsplit(" ", 1)[0]
            if instrument == "Tuba":
                instrument = "Trombone"  # The sequence puts both on a single staff.
        active = defaultdict(deque)
        ticks = 0
        for msg in track:
            ticks += msg.time
            if msg.type not in ("note_on", "note_off"):
                continue
            position = Fraction(ticks, midi.ticks_per_beat) - (10 if reference else 0)
            held = active[msg.channel, msg.note]
            if msg.type == "note_on" and msg.velocity:
                if not reference and (held or msg.channel == 9):
                    raise ValueError(f"Overlap or percussion in {path} track {index}")
                if reference and not 0 <= position < (139 if movement == 1 else 66):
                    continue
                key = instrument, position, msg.note
                events[key].append(None)
                held.append((key, len(events[key])-1))
            elif held:
                key, occurrence = held.popleft()
                events[key][occurrence] = position - key[1]
            elif not reference:
                raise ValueError(f"Unmatched release in {path} track {index}")
    if any(d is None or d <= 0 for lengths in events.values() for d in lengths):
        raise ValueError(f"Missing or invalid note duration in {path}")
    return events


def compare(reference, generated):
    # One-to-one matches, retaining multiplicity even for unison divisi.
    errors = []
    for key in reference.keys() & generated.keys():
        errors.extend(abs(a-b) for a, b in zip(sorted(reference[key]), sorted(generated[key])))
    target = sum(map(len, reference.values()))
    emitted = sum(map(len, generated.values()))
    hits = len(errors)
    print(f"Matched {hits}/{target} reference attacks, {emitted-hits} extra, "
          f"precision {hits/emitted:.1%}, recall {hits/target:.1%}, "
          f"F1 {2*hits/(target+emitted):.1%}")
    if errors:
        print(f"Median absolute release error {float(median(errors)):.3f} quarters, "
              f"{sum(e <= Fraction(1,16) for e in errors)/hits:.1%} within 1/16 quarter")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path)
    parser.add_argument("second", type=Path)
    parser.add_argument("--examples", type=Path, default=Path(__file__).parent)
    args = parser.parse_args()
    for number, source, new in ((1, args.first, "Symphonic"), (2, args.second, "Lyric-winds")):
        target = read(source, number, reference=True)
        for style in ("Khord", new):
            example = args.examples / f"Promenade-{number}-{style}.mid"
            print(example.name)
            compare(target, read(example, number))
