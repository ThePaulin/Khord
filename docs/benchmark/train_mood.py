"""Fit the mood planner without any benchmark input or reference work."""
import csv
import sys
from pathlib import Path

from planner import Model, engine
from rotate import archive, chunks, load
import pilot as p


def train_pair(model, inputs, labels, warp, realize):
    model.process(inputs[0][1], 'full', labels=labels, warp=warp)
    for part in chunks(inputs[1][1]):
        for light in (True, False):
            model.process(engine(realize, part, light), 'chords', light, labels, warp)


def fit(path,root):
    model = Model()
    with archive(path) as z, (root/'mood-training.csv').open('w') as stream:
        writer = csv.writer(stream,lineterminator='\n')
        writer.writerow(['folder','id','work','notes','attacks'])
        for work,indices in p.WORKS.items():
            if work == 3:  # An excerpt of the funeral march is a Dark reference.
                continue
            for i in indices:
                folder = 'liszt_classical_archives'
                inputs,ref,warp,labels,_ = load(z,folder,i,root/'anchors')
                train_pair(model, inputs, labels, warp, root/'realize')
                writer.writerow([folder,i,work,len(inputs[0][1]),len(ref)])
    model.save(root/'mood.json')


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
