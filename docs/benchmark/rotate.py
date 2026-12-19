"""Leave one complete symphony out, with a wrong-work control."""
import csv
import sys
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

import pilot as p


def load(z, folder, index, anchors):
    piano = p.read(z, index, 'solo', folder)[0]
    ref = p.read(z, index, 'orch', folder)[0]
    warp, coverage = p.align(piano, ref, anchors)
    labels = defaultdict(set)
    for t, pitch, name in ref:
        if name in p.INSTR:
            labels[round(t/p.GRID), pitch].add(name)
    return [('full', piano), ('chords', p.chords(piano))], ref, warp, labels, coverage


def archive(path):
    if sha256(Path(path).read_bytes()).hexdigest() != '79e70d651f179e7cc674db6b9113b17d290da3eb93a0e43f3dcecf74dbda3d75':
        raise ValueError('Unexpected LOP archive')
    return ZipFile(path)


def chunks(notes):
    while len(notes) > 20000:
        cut = 20000
        while notes[cut][0] == notes[cut-1][0]:
            cut -= 1
            if not cut:
                raise ValueError('Oversized attack')
        yield notes[:cut]
        notes = notes[cut:]
    yield notes


def rotate(path, engine, anchors, output):
    z = archive(path)
    data = {}
    for work, indices in p.WORKS.items():
        data[work] = [load(z, 'liszt_classical_archives', i, anchors) for i in indices]
        print('loaded', work, flush=True)
    with open(output, 'w') as stream:
        writer = csv.writer(stream)
        writer.writerow(['work','mode','system','reference','generated','exact','near',
                         'ref_changes','gen_changes','hits','precision','recall','f1','near_f1','change_f1'])
        for test in data:
            train = [w for w in data if w != test]
            models = {'paired': p.Planner(), 'shuffled': p.Planner()}
            for w, other in zip(train, train[4:]+train[:4]):
                for i,(inputs,_,warp,labels,_) in enumerate(data[w]):
                    wrong = data[other][i % len(data[other])]
                    for mode, notes in inputs:
                        models['paired'].process(notes,mode,labels,warp)
                        models['shuffled'].process(notes,mode,wrong[3],wrong[2])
            totals = defaultdict(lambda: Counter())
            for inputs,ref,warp,_,_ in data[test]:
                for mode, notes in inputs:
                    outputs = {k:v.process(notes,mode) for k,v in models.items()}
                    outputs['adaptive'] = [event for part in chunks(notes) for event in p.adaptive(engine,part)]
                    for k,out in outputs.items():
                        totals[mode,k].update(dict(enumerate(p.score(ref,out,warp))))
            for key,row in totals.items():
                counts = [row[i] for i in range(7)]
                writer.writerow([test,*key,*counts,*p.metrics(counts)])
            stream.flush()
            print('tested', test, flush=True)


if __name__ == '__main__':
    rotate(*sys.argv[1:])
