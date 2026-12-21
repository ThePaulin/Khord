"""Compare source attack coverage on two builds of native_mood.cpp."""
import argparse
from collections import Counter
import csv
from pathlib import Path
from statistics import mean
import subprocess

from mood import PALETTES, descriptions
from mood_diversity import TRANSFER, pairs
from mood_eval import HOLDOUT, INPUTS
import pilot as p
from rotate import archive


def coverage(binary, input_data, source):
    output = subprocess.check_output([binary], input=input_data, text=True)
    attacks = Counter((int(tick), int(pitch) % 12)
                      for _, _, tick, _, pitch, _ in csv.reader(output.splitlines()))
    return sum((source & attacks).values()) / source.total()


def compare(path, previous, candidate):
    prompts = list(descriptions())
    with archive(path) as z:
        for split, keys in [('development', INPUTS), ('validation', HOLDOUT), ('transfer', pairs(TRANSFER))]:
            results = []
            for folder, index in keys:
                piano = p.read(z, index, 'solo', folder)[0]
                source = Counter((tick, pitch % 12) for tick, _, pitch, _ in piano)
                payload = ''.join('%d %d %d %d\n' % note for note in piano)
                for mood in PALETTES:
                    data = f'{prompts.index(mood)} 0\n{payload}'
                    results.append((coverage(previous, data, source), coverage(candidate, data, source)))
            changed = sum(after > before for before, after in results)
            regressed = sum(after < before for before, after in results)
            print(split, len(results), f'{100 * mean(x[0] for x in results):.2f}%',
                  f'{100 * mean(x[1] for x in results):.2f}%', f'{changed} improved, {regressed} regressed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('archive', 'previous', 'candidate'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    compare(args.archive, args.previous, args.candidate)
