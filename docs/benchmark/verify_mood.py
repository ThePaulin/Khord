"""Independent check of exported GM notes and the balanced prompt matrix."""
import csv
from itertools import product
from pathlib import Path
from statistics import mean
import sys

import mido
from mood import PALETTES, descriptions
from mood_eval import INPUTS,HOLDOUT,HERE,WEIGHTS,archive,profile,centroid,classify
import pilot as p


def gm_name(name):
    return {'Violin II':'Violin I','Contrabassoon':'Bassoon',
            'Bass clarinet':'Clarinet'}.get(name,name)


def read_output(path):
    patches = {v[0]:gm_name(k) for k,v in p.INSTR.items()}
    midi = mido.MidiFile(path)
    if midi.ticks_per_beat!=p.PPQ:
        raise ValueError(path)
    for track in midi.tracks:
        programs = {}
        tick = 0
        for msg in track:
            tick += msg.time
            if msg.type=='program_change':
                programs[msg.channel] = patches[msg.program]
            if msg.type=='note_on' and msg.velocity:
                yield tick,msg.note,programs[msg.channel]


def verify(path,root):
    catalog = descriptions()
    with (root/'mood.csv').open() as f:
        cases = list(csv.DictReader(f))
    expected = set(product(INPUTS+HOLDOUT,('full','chords'),PALETTES))
    with (root/'mood-training.csv').open() as f:
        train = list(csv.DictReader(f))
    assert len(train)==30 and all(r['folder']=='liszt_classical_archives' and r['work']!='3' for r in train)
    groups = {key:[] for key in PALETTES}
    with archive(path) as z,(HERE/'mood-references.csv').open() as f:
        for r in csv.DictReader(f):
            events = p.read(z,int(r['id']),'orch',r['folder'])[0]
            groups[r['mood']].append(profile((t,q,gm_name(name)) for t,q,name in events))
    centers = {k:centroid(v) for k,v in groups.items()}
    for r in cases:
        key = r['folder'],int(r['id'])
        label = r['prompt']
        expected.remove((key,r['mode'],label))
        assert r['description']==catalog[label]
        assert r['split']==('validation' if key in HOLDOUT else 'development')
        assert int(r['correct'])==(r['nearest']==label)
        assert abs(float(r['overlap'])-sum(float(r[k])*w for k,w in WEIGHTS.items()))<1e-9
        midi = root/f"mood-{key[0]}-{key[1]}-{r['mode']}-{label}.mid"
        nearest,_ = classify(profile(read_output(midi)),centers)
        r['gm'] = int(nearest==label)
    assert not expected
    for split in ('development','validation','all'):
        part = [r for r in cases if split=='all' or r['split']==split]
        print(split,len(part),{k:round(mean(float(r[k]) for r in part),4)
                              for k in ('correct','gm','overlap',*WEIGHTS)})
    for label in PALETTES:
        part = [r for r in cases if r['prompt']==label and r['split']=='validation']
        print(label,sum(int(r['correct']) for r in part),len(part))


if __name__ == '__main__':
    verify(sys.argv[1],Path(sys.argv[2]))
