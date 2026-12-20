"""Fit a local planner and evaluate a frozen reload on unseen composers."""
import csv
import sys
from pathlib import Path
from time import perf_counter

import pilot as p
from planner import Model, DESKS, engine
from rotate import archive, chunks, load

# Explicit allowlist. Keep all Bouliane Brahms, Haydn, Mozart and Dvorak
# excerpts out of fitting. Exclude Ravel and duplicates of Beethoven.
TEST = {0:'Brahms',8:'Brahms',19:'Brahms',10:'Haydn',18:'Haydn',26:'Haydn',
        27:'Haydn',32:'Haydn',36:'Haydn',15:'Mozart',28:'Mozart',31:'Mozart',39:'Dvorak'}
TRAIN = {'liszt_classical_archives':range(34),
         'bouliane':[1,2,4,5,6,7,11,12,13,14,16,20,22,24,25,29,30,33,35,37,38],
         'hand_picked_Spotify':[0,8,9,10,11,12,15,17,18,19,20,21,23,24,
                                31,32,34,35,36,37,39,40,41,42,43,45,46,47,48,49,50,51,52,53,54,56,57,58,59,60]}


def main(path, directory):
    root = Path(directory)
    z = archive(path)
    exe = root/'realize'
    model = Model()
    assert not set(TEST).intersection(TRAIN['bouliane'])
    with (root/'manifest.csv').open('w') as stream:
        writer = csv.writer(stream)
        writer.writerow(['folder','id','split','piano','orchestra','anchors','source_bins','target_bins','matched','reason'])
        for folder,indices in TRAIN.items():
            for i in indices:
                try:
                    inputs,ref,warp,labels,coverage = load(z,folder,i,root/'anchors')
                except (ValueError,KeyError,EOFError) as error:
                    print('excluded',folder,i,error,flush=True)
                    writer.writerow([folder,i,'excluded',*(['']*6),str(error)])
                    continue
                piano = inputs[0][1]
                hits = sum(bool(labels.get((round(warp(t)/p.GRID),pitch),set()).intersection(DESKS))
                           for t,_,pitch,_ in piano)
                keep = hits >= .15*len(piano)
                writer.writerow([folder,i,'train' if keep else 'excluded',len(piano),len(ref),
                                 *coverage,hits,'' if keep else 'under 15% supported exact pitch'])
                stream.flush()
                if keep:
                    model.process(piano,'full',labels=labels,warp=warp)
                    for part in chunks(inputs[1][1]):
                        for light in (False,True):
                            model.process(engine(exe,part,light),'chords',light,labels,warp)
        model.save(root/'model.json')
        model = Model.load(root/'model.json')
        print('reloaded',len(model.rows),flush=True)
        with (root/'scores.csv').open('w') as results:
            scores = csv.writer(results)
            scores.writerow(['id','composer','mode','system','seconds','reference','generated',
                             'exact','near','ref_changes','gen_changes','hits',
                             'precision','recall','f1','near_f1','change_f1'])
            tests = [('bouliane',i,c) for i,c in TEST.items()]
            tests.extend(('hand_picked_Spotify',i,c) for i,c in
                         [(5,'Dvorak'), (7,'Mozart'), (13,'Grieg')])
            for source,i,composer in tests:
                inputs,ref,warp,_,coverage = load(z,source,i,root/'anchors')
                writer.writerow([source,i,'test',len(inputs[0][1]),len(ref),*coverage,'',''])
                for mode,notes in inputs:
                    for system in ('planner','adaptive','rhythm'):
                        start = perf_counter()
                        out = (model.generate(exe,notes,mode,rhythm=system=='rhythm') if system!='adaptive'
                               else p.adaptive(root/'adaptive',notes))
                        elapsed = perf_counter()-start
                        counts = p.score(ref,out,warp)
                        scores.writerow([i,composer,mode,system,elapsed,*counts,*p.metrics(counts)])
                        p.export(root/f'{i}-{mode}-{system}.mid',out,[])
                print('tested',i,flush=True)


if __name__ == '__main__':
    main(*sys.argv[1:])
