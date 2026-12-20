"""Decode the offline temporal model through Khord's bounded desk writer."""
import csv
import json
import sys
from pathlib import Path

import numpy as np
import torch

from sequence_model import DESKS, OFFSETS, archive, engine, features, load, network, p
from transfer import IMSLP


def restore(root):
    torch.set_num_threads(2)
    model = network()
    model.load_state_dict(torch.load(root/'sequence.pt', map_location='cpu', weights_only=True))
    return model.eval()


@torch.inference_mode()
def predict(model, notes, mode):
    x = torch.from_numpy(features(notes, mode)).T.unsqueeze(0)
    return model(x)[0].T.sigmoid().numpy().reshape(len(notes),len(OFFSETS),len(DESKS))


def decode(notes, mode, scores):
    plan = []
    for (t,end,q,v), probs in zip(notes,scores):
        if mode == 'full':
            probs = probs[:1]
        candidates = []
        for index in np.argsort(-probs, axis=None):
            j, desk = divmod(int(index),len(DESKS))
            dt,dq = OFFSETS[j]
            _,lo,hi = p.INSTR[DESKS[desk]]
            if t+dt >= end or not lo <= q+dq <= hi:
                continue
            confidence = probs[j,desk]
            if dt and confidence < .055:
                continue
            if candidates and confidence < (.14 if mode=='full' else .045):
                break
            candidates.append((desk,int(bool(candidates)),t+dt,end,q+dq,v))
            if len(candidates) == (2 if mode=='full' else 3):
                break
        plan.extend(candidates)
    return sorted(plan,key=lambda n:(n[2],n[1]))


def full_plan(counts, notes, scores, voices=None):
    """Combine contextual count scores with the temporal section posterior."""
    predictions = []
    counts.process(notes,'full',predictions=predictions)
    prior = np.zeros_like(scores[:,0])
    for i,(note,row) in enumerate(predictions):
        if note != notes[i]:
            raise ValueError('Mismatched prediction order')
        for desk,value in row.items():
            prior[i,desk] = value
    combined = .85*prior + .15*scores[:,0]
    if voices is not None:
        from voice_context import estimates
        for i,row in enumerate(estimates(voices,notes)):
            if row:
                combined[i] *= .75
                for d,v in row.items():
                    combined[i,d] += .25*v
    ranked = np.argsort(-combined,axis=1)[:,:2]
    plan = []
    for i,(primary,other) in enumerate(ranked):
        plan.append((int(primary),0,*notes[i]))
        if combined[i,other] >= .75*combined[i,primary]:
            plan.append((int(other),1,*notes[i]))
    return plan


def generate(model, root, notes, mode, blend=False):
    if not 0 < len(notes) <= 20000 or mode not in ('full','chords'):
        raise ValueError('Expected 1–20000 notes in full or chords mode')
    notes = sorted(notes,key=lambda n:(n[0],n[2]))
    if blend and mode == 'full':
        from brass import specialist
        brass = specialist(root,notes)
        if brass:
            return engine(root/'realize',notes,False,plan=brass)
    scores = predict(model,notes,mode)
    if blend and mode == 'full':
        from planner import Model
        from timing import retime
        counts = Model.load(root/'model.json')
        voices = json.loads((root/'voices.json').read_text())
        plan = full_plan(counts,notes,scores,voices)
        from octaves import candidates
        rows = json.loads((root/'octaves.json').read_text())
        plan.extend(event for confidence,event in candidates(rows,notes) if confidence >= .24)
        plan = retime(json.loads((root/'timing.json').read_text()),notes,plan)
    elif blend and mode == 'chords':
        from beat_eval import blended_plan
        from intervals import augment, proposals
        plan = blended_plan(root,notes,scores,OFFSETS)
        rows = json.loads((root/'intervals.json').read_text())
        plan = augment(plan,proposals(rows,notes,mode),.08)
        from direct_eval import predict as direct_events
        plan = augment(plan,direct_events(root,notes,mode),.12)
    else:
        plan = decode(notes,mode,scores)
    return engine(root/'realize',notes,False,plan=plan)


def evaluate(path, root, hybrid=False):
    system = 'hybrid' if hybrid else 'sequence'

    model = restore(root)
    with (root/'manifest.csv').open() as stream:
        tests = [(r['folder'],int(r['id'])) for r in csv.DictReader(stream) if r['split']=='test']
    tests.extend(('imslp',i) for i in IMSLP)
    with archive(path) as z, (root/f'{system}.csv').open('w') as stream:
        writer = csv.writer(stream,lineterminator='\n')
        writer.writerow(['folder','id','mode','precision','recall','f1','near_f1','change_f1'])
        for folder,i in tests:
            inputs,ref,warp,_,_ = load(z,folder,i,root/'anchors')
            for mode,notes in inputs:
                out = generate(model,root,notes,mode,blend=hybrid)
                writer.writerow([folder,i,mode,*p.metrics(p.score(ref,out,warp))])
                p.export(root/f'{folder}-{i}-{mode}-{system}.mid',out,[])


if __name__ == '__main__':
    evaluate(sys.argv[1],Path(sys.argv[2]),'--hybrid' in sys.argv[3:])
