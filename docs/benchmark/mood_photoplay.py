"""Leave-one-cue-out trial on manually read Library of Congress score excerpts."""
import argparse
from collections import defaultdict
from pathlib import Path

import pilot as p
from mood_jazz import score
from planner import DESKS, Model

# Each tuple holds the attack, duration and sounding MIDI pitches.
# Timing is in sixteenths. The excerpts begin at the first printed note/rest.
MISTERIOSO_BASS = (36, 38, 39, 36, 38, 39, 36, 38,
                   39, 36, 38, 39, 36, 38, 39, 36, 38, 39, 36, 38, 39, 36, 38, 39)
MISTERIOSO_REED = ((32,14,60), (46,2,59), (48,14,63), (62,2,62),
                   (64,16,66), (80,16,67))

TALL_STORY_PIANO = (
    (0,2,57,69), (2,4,62,74), (4,2,50,54,57), (6,4,69),
    (8,2,49,52,55,57), (10,1,66), (11,1,64), (12,4,62),
    (12,2,48,54,57), (14,2,47,50,56), (16,2,45,52,55,61,69),
    (18,2,50,54,57,62,66), (20,2,50,54,57,62), (22,2,66),
    (24,2,49,54,57,69),
)
TALL_STORY_CORNET = ((0,2,69), (2,4,74), (6,4,69), (10,1,66), (11,1,64),
                      (12,4,62), (16,2,69), (18,2,66), (20,2,62), (22,2,66), (24,2,69))
TALL_STORY_CELLO = ((4,2,50), (8,2,49), (12,2,48), (14,2,47), (16,2,45),
                    (18,2,50), (20,2,50), (24,2,49))

# Misterioso, bars 1–6. Piano and selected marked parts on scan images
# 2 and 9–15. Cue notes in tacet measures are omitted.
# A Tall Story, an upbeat and bars 1–3 on scan images 2, 20, 22, 26, 28,
# 30 and 32. Only the transcribed desks enter the score.
CUES = {
    'misterioso': (
        tuple((i*4,4,q-12,q-24) for i,q in enumerate(MISTERIOSO_BASS)) +
        MISTERIOSO_REED[:4] + ((64,32,60), (64,16,54,66), (80,16,55,67)),
        {
            'Cello': tuple((i*4,4,q) for i,q in enumerate(MISTERIOSO_BASS)),
            'Double bass': tuple((i*4,4,q) for i,q in enumerate(MISTERIOSO_BASS)),
            'Oboe': MISTERIOSO_REED,
            'Clarinet': MISTERIOSO_REED,
            'Flute': ((64,32,63),),
            'Trombone': ((64,32,60),),
        },
        54,
    ),
    'tall-story': (
        TALL_STORY_PIANO,
        {
            'Cello': TALL_STORY_CELLO,
            'Double bass': tuple((t,d,q-12) for t,d,q in TALL_STORY_CELLO),
            'Trumpet': TALL_STORY_CORNET,
            'Trombone': tuple((t,d,q-12) for t,d,q in TALL_STORY_CORNET),
            'Oboe': ((4,2,81), (8,2,79), (12,2,81), (14,2,80), (16,2,79),
                     (18,2,78), (20,2,81), (24,2,83)),
            'Clarinet': ((4,2,78), (8,2,76), (12,2,78), (14,2,74), (16,2,76),
                         (18,2,74), (20,2,74), (24,2,78)),
        },
        92,
    ),
}


def load(excerpt):
    piano, parts, velocity = excerpt
    notes = sorted((start * p.GRID, (start + length) * p.GRID, pitch, velocity)
                   for start, length, *pitches in piano
                   for pitch in pitches)
    labels = defaultdict(set)
    for desk, events in parts.items():
        for start, _, pitch in events:
            labels[start, pitch].add(desk)
    return notes, labels, [DESKS.index(desk) for desk in parts]


def compare(weights):
    cues = {name: load(excerpt) for name, excerpt in CUES.items()}
    for test, train in (('misterioso', 'tall-story'), ('tall-story', 'misterioso')):
        baseline = Model.load(weights)
        mixed = Model.load(weights)
        notes, labels, _ = cues[train]
        mixed.process(notes, 'full', labels=labels, warp=lambda t: t)
        notes, labels, desks = cues[test]
        reference = {(tick, pitch, desk) for (tick, pitch), names in labels.items() for desk in names}
        for name, model in [('Beethoven', baseline), ('with film cue', mixed)]:
            predicted, hits, actual, f1 = score(model, notes, reference, desks)
            print(test, name, f'{100 * f1:.2f}%', f'{hits} hits / {predicted} planned / {actual} reference')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('beethoven_model', type=Path)
    compare(parser.parse_args().beethoven_model)
