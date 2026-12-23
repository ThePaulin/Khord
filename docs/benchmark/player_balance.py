"""Compare Individual players with the standard native planner on varied works."""
import argparse
from collections import Counter
import csv
from pathlib import Path
import subprocess
from zipfile import ZipFile

import mido
from mood_eval import family
from pilot import chords, read


MOODS = {0: "Full", 1: "Thin", 2: "Dark", 3: "Bright", 5: "Airy",
         6: "Chamber", 9: "Processional brass", 10: "Pastoral winds"}
PANEL = {"bouliane": (0, 8, 10, 11, 18, 26, 36),
         "hand_picked_Spotify": (13, 18, 21, 63, 64),
         "imslp": (11, 16, 23, 50, 56, 63, 86)}
GATE = Path(__file__).parent / "individual-players/great-gate-piano.mid"


def gate_notes():
    midi = mido.MidiFile(GATE)
    assert midi.ticks_per_beat == 384
    notes = []
    for track in midi.tracks:
        held = {}
        tick = 0
        for event in track:
            tick += event.time
            if event.type not in ("note_on", "note_off") or event.channel == 9:
                continue
            key = event.channel, event.note
            if event.type == "note_on" and event.velocity:
                assert key not in held
                held[key] = tick, event.velocity
            else:
                start, velocity = held.pop(key)
                notes.append((start, tick, event.note, velocity))
        assert not held
    return notes


def render(binary, mood, block, players, doubling, payload):
    data = f"{mood} {int(block)} {int(players)} {int(doubling)} 384\n{payload}"
    lines = subprocess.check_output([binary, "balance"], input=data, text=True).splitlines()
    notes = []
    for instrument, _, start, end, pitch, _, slot, low, high in csv.reader(lines[1:]):
        start, end, pitch, slot, low, high = map(int, (start, end, pitch, slot, low, high))
        assert low <= pitch <= high and start < end, (instrument, pitch, start, end)
        notes.append((instrument, start, end, pitch, slot))
    if players:
        releases = Counter()
        for instrument, start, end, _, slot in sorted(notes, key=lambda note: note[1]):
            assert 0 <= slot < 14 and start >= releases[slot], (instrument, slot, start, end)
            releases[slot] = end
    return int(lines[0]), notes


def mix(notes, *, by_family=False, duration=False):
    counts = Counter()
    for instrument, start, end, _, _ in notes:
        counts[family(instrument) if by_family else instrument] += end - start if duration else 1
    return counts


def distance(reference, candidate):
    """Fraction of total share that would have to move between categories."""
    return sum(abs(reference[key] / reference.total() - candidate[key] / candidate.total())
               for key in reference.keys() | candidate.keys()) / 2


def measure(before, after, name, source):
    for block, input_notes in ((False, source), (True, chords(source))):
        payload = "".join("%d %d %d %d\n" % note for note in input_notes)
        for mood, label in MOODS.items():
            for doubling in ((False, True) if mood == 0 else (False,)):
                standard = render(before, mood, block, False, doubling, payload)
                assert standard == render(after, mood, block, False, doubling, payload), (name, label, block)
                row = dict(piece=name, input="chords" if block else "piano", mood=label,
                           doubling=int(doubling), source_notes=len(input_notes))
                for version, binary in (("before", before), ("after", after)):
                    omitted, notes = render(binary, mood, block, True, doubling, payload)
                    row[f"{version}_omitted"] = omitted
                    for metric, options in (("desk_attacks", {}), ("desk_time", {"duration": True}),
                                            ("family_time", {"by_family": True, "duration": True})):
                        row[f"{version}_{metric}"] = round(distance(mix(standard[1], **options),
                                                                    mix(notes, **options)), 6)
                    if not block:
                        source_intervals = Counter((s, e, p % 12) for s, e, p, _ in input_notes)
                        output_intervals = Counter((s, e, p % 12) for _, s, e, p, _ in notes)
                        row[f"{version}_intervals"] = (source_intervals & output_intervals).total()
                    if name == GATE.stem and not block and mood == 3:
                        print(version, dict(mix(notes)), "section tracks", dict(mix(standard[1])))
                yield row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for argument in ("archive", "before", "after", "output"):
        parser.add_argument(argument, type=Path)
    args = parser.parse_args()
    rows = list(measure(args.before, args.after, GATE.stem, gate_notes()))
    with ZipFile(args.archive) as archive:
        for folder, indices in PANEL.items():
            for index in indices:
                notes, _, path = read(archive, index, "solo", folder)
                rows.extend(measure(args.before, args.after, Path(path).stem.removesuffix("_solo"), notes))
    columns = list(dict.fromkeys(key for row in rows for key in row))
    with args.output.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=columns, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
