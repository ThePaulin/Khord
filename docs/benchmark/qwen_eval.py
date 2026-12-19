"""Prepare supervised note windows or score Qwen with the existing writer."""
import csv
import sys
from pathlib import Path

import numpy as np

from sequence_eval import archive, decode, engine, features, load, p
from sequence_model import examples

root = Path('build/planner')
data_root = Path('build/qrun')
long_run = '--long' in sys.argv
work = data_root/'two_epochs' if long_run else data_root
work.mkdir(exist_ok=True)
path = sys.argv[1]
if long_run and sys.argv[2] == 'prepare':
    raise ValueError('Prepare shared data without --long')
if sys.argv[2] not in ('prepare', 'score'):
    raise ValueError('Expected prepare or score')
prepare = sys.argv[2] == 'prepare'


def windows(a):
    return np.pad(a, ((0, -len(a) % 128), (0, 0))).reshape(-1, 128, a.shape[-1])


with open(root/'hybrid.csv') as stream:
    rows = list(csv.DictReader(stream))
with open(root/'fresh.csv') as stream:
    rows.extend(dict(r, folder='imslp') for r in csv.DictReader(stream) if r['system']=='hybrid')
assert len(set((r['folder'], r['id'], r['mode']) for r in rows)) == len(rows) == 68

with open(root/'manifest.csv') as stream:
    training = {(r['folder'], r['id']) for r in csv.DictReader(stream) if r['split'] == 'train'}
test = {(r['folder'], r['id']) for r in rows}
assert len(test) == 34 and training.isdisjoint(test)

if prepare:
    pairs = list(examples(path, root))
    x, y = [np.concatenate(list(map(windows, arrays))) for arrays in zip(*pairs)]
    print(x.shape, y.shape, flush=True)
    np.savez(work/'train.npz', x=x, y=y)

cases = []
with archive(path) as z:
    for k, row in enumerate(rows):
        folder, i, mode = row['folder'], int(row['id']), row['mode']
        inputs, ref, warp, _, _ = load(z, folder, i, root/'anchors')
        notes = sorted(dict(inputs)[mode], key=lambda n: (n[0], n[2]))
        if prepare:
            cases.append(windows(features(notes, mode)))
            continue
        scores = np.load(work/f'{k}.npy')[:len(notes)]
        out = engine(root/'realize', notes, False, plan=decode(notes, mode, scores))
        cases.append([folder, i, mode, row['f1'], *p.metrics(p.score(ref, out, warp))])
        p.export(work/f'{folder}-{i}-{mode}.mid', out, [])

if prepare:
    np.savez(work/'test.npz', *cases)
else:
    with open(work/'comparison.csv', 'w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow('folder id mode hybrid_f1 precision recall f1 near_f1 change_f1'.split())
        writer.writerows(cases)
