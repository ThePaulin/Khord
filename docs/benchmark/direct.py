"""Direct section and timing predictions at every playable MIDI pitch."""
import csv
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np

from planner import DESKS, engine
from rotate import archive, load
from train import TRAIN
import pilot as p

PITCHES = np.arange(22,104)
GRID = p.GRID


def cells(notes):
    last = max(end for t,end,q,v in notes)
    if last > GRID*100000:
        raise ValueError('Input exceeds 100000 timing cells')
    size = 2+last//GRID
    attacks = np.zeros((size,128),np.float32)
    residual = np.zeros_like(attacks)
    duration = np.zeros_like(attacks)
    for t,end,q,v in notes:
        i = (t+GRID//2)//GRID
        attacks[i,q] = v/100
        residual[i,q] = (t-i*GRID)/GRID
        duration[i,q] = min(3,(end-t)/p.PPQ)
    return attacks,residual,duration


def features(arrays, mode, i, q):
    x,offset,length = arrays
    active = x>0
    high = 127-active[:,::-1].argmax(1)
    low = active.argmax(1)
    density = active.sum(1)
    near = np.maximum.reduce([np.roll(x,n,axis=0) for n in (-2,-1,0,1,2)])
    pcs = np.pad(x,((0,0),(0,4))).reshape(len(x),11,12).max(1)
    return np.column_stack([
        np.full(len(q),mode=='chords'), (q-60)/18, i%4==0,i%2==0,i%8==0,
        density[i]/4, (high[i]-q)/12,(q-low[i])/12,
        q==high[i],q==low[i],x[i,q],offset[i,q],length[i,q],
        x[i,q-12],x[i,q+12],near[i,q],near[i,q-12],near[i,q+12],
        *[x[np.clip(i+k,0,len(x)-1),q] for k in (-4,-2,-1,1,2,4)],
        *[pcs[i,(q+k)%12] for k in range(12)],
        *[pcs[np.clip(i+k,0,len(x)-1),q%12] for k in (-4,-2,-1,1,2,4)],
    ]).astype(np.float32)


def samples(notes,mode,ref,warp,rng):
    arrays = cells(notes)
    size = len(arrays[0])
    labels = defaultdict(list)
    for t,q,name in ref:
        if name in DESKS and p.INSTR[name][1]<=q<=p.INSTR[name][2]:
            labels[(t+GRID//2)//GRID,q].append((DESKS.index(name),(t+GRID//2)%GRID))
    # Keep all positive cells and one random background pitch per frame.
    pairs = {(i,int(q)) for i,q in enumerate(rng.choice(PITCHES,size))}
    positive = {}
    by_tick = defaultdict(list)
    for (tick,q),events in labels.items():
        by_tick[tick].append((q,events))
    for i in range(size):
        for q,events in by_tick.get(warp(i*GRID)//GRID,()):
            positive[i,q] = events
    pairs.update(positive)
    i,q = np.array(sorted(pairs)).T
    y = np.zeros((len(i),len(DESKS)+1),np.int16)
    y[:,-1] = -1
    for j,key in enumerate(zip(i,q)):
        for desk,offset in positive.get(key,()):
            y[j,desk] = 1
            y[j,-1] = offset
    return features(arrays,mode,i,q),y


def fit(path,root):
    import torch
    from torch import nn
    torch.manual_seed(135)
    torch.set_num_threads(4)
    rng = np.random.default_rng(135)
    data = []
    with archive(path) as z, (root/'manifest.csv').open() as f:
        for row in csv.DictReader(f):
            if row['split']!='train':
                continue
            folder,index = row['folder'],int(row['id'])
            if index not in TRAIN[folder]:
                raise ValueError('Unexpected training file')
            inputs,ref,warp,_,_ = load(z,folder,index,root/'anchors')
            for mode,notes in inputs:
                data.append(samples(notes,mode,ref,warp,rng))
    x,y = [torch.from_numpy(np.concatenate(a)) for a in zip(*data)]
    del data
    print(x.shape,flush=True)
    model = nn.Sequential(nn.Linear(x.shape[1],64),nn.ReLU(),nn.Linear(64,64),nn.ReLU(),
                          nn.Linear(64,len(DESKS)+GRID))
    optimizer = torch.optim.AdamW(model.parameters(),lr=.004)
    for epoch in range(6):
        total = 0
        for ids in torch.randperm(len(x)).split(4096):
            out = model(x[ids])
            target = y[ids]
            loss = nn.functional.binary_cross_entropy_with_logits(
                out[:,:len(DESKS)],target[:,:-1].float(),reduction='none').sum(1)
            weight = torch.where(target[:,-1]<0,1.,1/len(PITCHES))
            # Correct the sampled background rate. Residual loss only uses attacks.
            cost = (weight*loss).sum()/len(ids) + .01*nn.functional.cross_entropy(
                out[:,len(DESKS):],target[:,-1].long(),ignore_index=-1)
            optimizer.zero_grad()
            cost.backward()
            optimizer.step()
            total += cost.item()
        print(epoch,total,flush=True)
        np.savez(root/'direct.npz',*[v.detach().numpy() for v in model.parameters()])


if __name__ == '__main__':
    fit(sys.argv[1],Path(sys.argv[2]))
