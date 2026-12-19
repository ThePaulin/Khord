"""Offline temporal convolution over source notes, with independent desk logits."""
import csv
import sys
from collections import defaultdict
from itertools import groupby
from pathlib import Path

import numpy as np
import torch
from torch import nn

import pilot as p
from planner import DESKS, engine
from rotate import archive, load
from train import TRAIN

OFFSETS = ((0, 0),) + tuple((dt, dq) for dt in (0, p.PPQ//2)
                              for dq in (-24,-12,0,12,24) if dt or dq)
WIDTH = 64
WINDOW = 128


def features(notes, mode):
    rows = []
    last = -p.PPQ
    for t, group in groupby(notes, lambda n:n[0]):
        block = sorted(group, key=lambda n:n[2])
        for i, (_, end, q, v) in enumerate(block):
            rows.append([(q-60)/18, v/100, min(4,(end-t)/p.PPQ),
                         min(4,(t-last)/p.PPQ), len(block)/4, i/4,
                         i == 0, i == len(block)-1, (q-block[0][2])/12,
                         (block[-1][2]-q)/12, mode=='chords',
                         t%p.PPQ==0, t%(p.PPQ//2)==0, t%(2*p.PPQ)==0,
                         *[q%12==k for k in range(12)]])
        last = t
    return np.asarray(rows, dtype=np.float32)


class Residual(nn.Module):
    def __init__(self, dilation):
        super().__init__()
        self.layers = nn.Sequential(nn.Conv1d(WIDTH,WIDTH,3,padding=dilation,dilation=dilation),
                                    nn.BatchNorm1d(WIDTH),nn.SiLU(),nn.Dropout(.12))

    def forward(self, x):
        return x + self.layers(x)


def network():
    return nn.Sequential(nn.Conv1d(26,WIDTH,1), *[Residual(d) for d in (1,2,4,8)],
                         nn.Conv1d(WIDTH,len(OFFSETS)*len(DESKS),1))


def examples(path, root):
    with archive(path) as z, (root/'manifest.csv').open() as stream:
        for row in csv.DictReader(stream):
            if row['split'] != 'train':
                continue
            folder, index = row['folder'], int(row['id'])
            if index not in TRAIN[folder]:
                raise ValueError('Outside training allowlist')
            inputs, ref, warp, _, _ = load(z,folder,index,root/'anchors')
            labels = defaultdict(list)
            for t,q,name in ref:
                if name in DESKS:
                    labels[round(t/p.GRID),q].append(DESKS.index(name))
            for mode, notes in inputs:
                notes = sorted(notes, key=lambda n:(n[0],n[2]))
                y = np.zeros((len(notes),len(OFFSETS),len(DESKS)),dtype=np.uint8)
                for i,(t,_,q,_) in enumerate(notes):
                    for j,(dt,dq) in enumerate(OFFSETS if mode=='chords' else OFFSETS[:1]):
                        for desk in labels.get((round(warp(t+dt)/p.GRID),q+dq),()):
                            y[i,j,desk] = 1
                yield features(notes,mode), y.reshape(len(notes),-1)


def fit(path, root):
    torch.manual_seed(42)
    torch.set_num_threads(4)
    blocks = []
    for x,y in examples(path,root):
        n = len(x)//WINDOW
        if n:
            blocks.append((x[:n*WINDOW].reshape(n,WINDOW,-1),y[:n*WINDOW].reshape(n,WINDOW,-1)))
    x,y = [torch.from_numpy(np.concatenate(a)).transpose(1,2).contiguous() for a in zip(*blocks)]
    print(x.shape, y.shape, flush=True)
    model = network()
    optimizer = torch.optim.AdamW(model.parameters(), lr=.003)
    for epoch in range(12):
        running = 0
        for ids in torch.randperm(len(x)).split(48):
            batch = x[ids]
            logits = model(batch)
            loss = nn.functional.binary_cross_entropy_with_logits(logits,y[ids].float(),reduction='none')
            # The full reduction only predicts instruments for the input pitch.
            cost = loss[:,:len(DESKS)].mean() + (loss[:,len(DESKS):]*batch[:,10:11]).mean()*6
            optimizer.zero_grad()
            cost.backward()
            optimizer.step()
            running += cost.item()
        print(epoch,running,flush=True)
        torch.save(model.state_dict(),root/'sequence.pt')


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
