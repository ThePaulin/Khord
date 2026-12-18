"""Compare frozen Adaptive builds on the same piano and orchestral editions."""
import argparse
import io
from collections import defaultdict
from pathlib import Path
from zipfile import ZipFile

import mido

from compare import CASES, PPQ, align, generate, matches, reference

UNSEEN = [
    ("two-jews", 6, 0, 139),
    ("promenade-6", 8, 12, 144),
    ("baba", 9, 4, 476),
    ("great-gate", 9, 476, 1212),
]

# Piano beat and change in offset, determined from source editions only.
# Extra bars and pickups stay in the scored denominator.
CHANGES = {
    "two-jews": [(0, 8 - 1/16), (103, 4)],
    "promenade-6": [(0, 3)],
    "baba": [(188, 4)],
    "great-gate": [(0, -1), (453, 4), (648, 4), (652, 4), (672, 4),
                   (676, 4), (680, 4), (684, 4), (693, 8)],
}


def aligned(name, number, output):
    for tick, pitch, inst in align(name, number, output):
        delta = sum(int(change * PPQ) for beat, change in CHANGES.get(name, [])
                    if tick >= beat * PPQ)
        yield tick + delta, pitch, inst


def changes(events):
    """Sections starting or stopping attacks between consecutive quarter beats."""
    beats = defaultdict(set)
    for tick, _, section in events:
        beats[tick // PPQ].add(section)
    transitions = set()
    for beat in range(min(beats) + 1, max(beats) + 1):
        previous, current = beats[beat - 1], beats[beat]
        if previous and current:
            for section in previous ^ current:
                transitions.add((beat, section, section in current))
    return transitions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("before", "after", "piano_zip", "references"):
        parser.add_argument(field, type=Path)
    args = parser.parse_args()
    print("movement,version,target,output,hits,precision,recall,f1,tolerant_f1,target_changes,output_changes,matched_changes,change_f1")
    with ZipFile(args.piano_zip) as archive:
        for name, number, start, end in CASES + UNSEEN:
            piano = mido.MidiFile(file=io.BytesIO(archive.read(name + ".mid")))
            ref = reference(args.references / f"{number}.mid", number, start, end)
            for version, engine in [("0.3.5", args.before), ("0.3.6", args.after)]:
                notes = generate(engine.resolve(), "adaptive", piano)
                output = list(aligned(name, number, notes))
                hits = matches(ref, output, 0)
                relaxed = matches(ref, output, PPQ // 8)
                total = len(ref) + len(output)
                expected, observed = changes(ref), changes(output)
                common = len(expected & observed)
                print(f"{name},{version},{len(ref)},{len(output)},{hits},"
                      f"{hits/len(output):.4f},{hits/len(ref):.4f},"
                      f"{2*hits/total:.4f},{2*relaxed/total:.4f},"
                      f"{len(expected)},{len(observed)},{common},"
                      f"{2*common/(len(expected)+len(observed)):.4f}")


if __name__ == "__main__":
    main()
