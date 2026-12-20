"""Evaluate unconstrained pitch and timing proposals using NumPy CPU inference."""
import csv
import sys
from pathlib import Path

import numpy as np
from direct import DESKS, GRID, PITCHES, archive, cells, engine, features, load, p
from transfer import IMSLP


def predict(root,notes,mode):
    with np.load(root/'direct.npz') as checkpoint:
        weights = [checkpoint[name] for name in checkpoint.files]
    arrays = cells(notes)
    n = len(arrays[0])
    valid = np.array([[p.INSTR[name][1]<=q<=p.INSTR[name][2] for name in DESKS]
                      for q in PITCHES])
    for first in range(0,n,512):
        frames = np.arange(first,min(first+512,n))
        i = np.repeat(frames,len(PITCHES))
        q = np.tile(PITCHES,len(frames))
        x = features(arrays,mode,i,q)
        for w,b in zip(weights[::2],weights[1::2]):
            raw = x@w.T+b
            x = np.maximum(raw,0)
        offsets = raw[:,len(DESKS):].argmax(1)-GRID//2
        s = raw[:,:len(DESKS)].reshape(len(frames),len(PITCHES),-1)
        s[:,~valid] = -np.inf
        for k,frame in enumerate(frames):
            best = np.argsort(-s[k],axis=None)[:16]
            for index in best:
                pos,d = divmod(int(index),len(DESKS))
                logit = float(s[k,pos,d])
                if logit < -5:
                    break
                pitch = int(PITCHES[pos])
                t = max(0,int(frame*GRID+offsets[k*len(PITCHES)+pos]))
                duration = max(GRID,int(arrays[2][frame,pitch]*p.PPQ))
                velocity = int(round(arrays[0][frame,pitch]*100)) or 76
                yield 1/(1+np.exp(-logit)),(d,0,t,t+duration,pitch,velocity)


def evaluate(path,root):
    with (root/'manifest.csv').open() as stream:
        cases = [('main',r['folder'],int(r['id'])) for r in csv.DictReader(stream) if r['split']=='test']
    cases.extend(('transfer','imslp',i) for i in IMSLP)
    with (root/'fresh.csv').open() as stream:
        cases.extend(('additional','imslp',i) for i in sorted({int(r['id']) for r in csv.DictReader(stream)}))
    with archive(path) as z,(root/'direct.csv').open('w') as stream:
        writer = csv.writer(stream,lineterminator='\n')
        writer.writerow(['split','id','mode','cutoff','generated','precision','recall','f1','near_f1','change_f1'])
        for split,folder,i in cases:
            inputs,ref,warp,_,_ = load(z,folder,i,root/'anchors')
            for mode,notes in inputs:
                events = list(predict(root,notes,mode))
                for threshold in ([.10,.15,.20,.25] if mode=='full' else [.025,.04,.055,.07]):
                    plan = [e for s,e in events if s>=threshold]
                    if not plan:
                        plan = [max(events)[1]]
                    out = engine(root/'realize',notes,False,plan=sorted(plan,key=lambda e:e[2]))
                    writer.writerow([split,i,mode,threshold,len(out),*p.metrics(p.score(ref,out,warp))])
            stream.flush()


if __name__ == '__main__':
    evaluate(sys.argv[1],Path(sys.argv[2]))
