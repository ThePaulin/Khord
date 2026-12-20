"""Compare the Beethoven fit with two mixtures of additional orchestration pairs."""
import argparse
import csv
from pathlib import Path

import pilot as p
from mood_eval import HOLDOUT, INPUTS, centroid, classify, profile, references
from planner import DESKS, Model
from rotate import archive, load
from train_mood import train_pair

ADDITIONAL = {
    'bouliane': (2, 6, 13, 22, 24, 25, 28, 33),
    'hand_picked_Spotify': (31, 32, 37, 39, 45, 47, 50, 51, 54, 56, 59),
    'imslp': (12, 13, 36, 55, 62, 67, 77),
}
TRANSFER = {
    'bouliane': (7, 17, 20),
    'hand_picked_Spotify': (13, 16, 18, 21, 63, 64),
    'imslp': (34, 53, 54, 57, 75),
}


def pairs(groups):
    return [(folder, index) for folder, indices in groups.items() for index in indices]


def fit(z, root, output, baseline):
    delta = Model()
    for folder, index in pairs(ADDITIONAL):
        inputs, ref, warp, labels, _ = load(z, folder, index, root/'anchors')
        if not any(name in DESKS for _, _, name in ref):
            raise ValueError(f'No supported desks in {folder}/{index}')
        train_pair(delta, inputs, labels, warp, root/'realize')
    for weight in (1, 8):
        model = Model.load(baseline)
        for key, row in delta.rows.items():
            model.rows[key].update({token: count * weight for token, count in row.items()})
        model.save(output/f'mood-extra-{weight}.json')


def evaluate(z, root, output, baseline):
    centers = {key: centroid(group) for key, group in references(z).items()}
    models = {0: Model.load(baseline)}
    for weight in (1, 8):
        models[weight] = Model.load(output/f'mood-extra-{weight}.json')
    splits = {'development': INPUTS, 'validation': HOLDOUT, 'transfer': pairs(TRANSFER)}
    with (output/'mood-diversity.csv').open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['split', 'folder', 'id', 'mode', 'prompt', 'weight', 'correct', 'overlap', 'margin'])
        for split, keys in splits.items():
            for folder, index in keys:
                piano = p.read(z, index, 'solo', folder)[0]
                for mode, notes in [('full', piano), ('chords', p.chords(piano))]:
                    for prompt in centers:
                        for weight, model in models.items():
                            events = model.generate(root/'realize', notes, mode, mood=prompt)
                            query = profile((t, q, name) for name, _, t, _, q, _ in events)
                            nearest, scores = classify(query, centers)
                            margin = scores[prompt] - max(v for k, v in scores.items() if k != prompt)
                            writer.writerow([split, folder, index, mode, prompt, weight,
                                             int(nearest == prompt), scores[prompt], margin])
                stream.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('root', type=Path, help='Directory containing anchors, realize and the Beethoven mood.json')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    baseline = args.root/'mood.json'
    with archive(args.archive) as z:
        fit(z, args.root, args.output, baseline)
        evaluate(z, args.root, args.output, baseline)


if __name__ == '__main__':
    main()
