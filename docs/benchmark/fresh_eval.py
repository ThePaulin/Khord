"""Frozen comparison on additional IMSLP pairs, including unsupported sections."""
import csv
import sys
from pathlib import Path

from planner import Model, DESKS
from sequence_eval import generate, restore
from rotate import archive, load
from transfer import IMSLP
import pilot as p

# One edition per work. 14 repeats 12. Keep zero-coverage files visible.
FRESH = (0,3,9,12,13,54,60,61,76,82)


def main(path,root):
    if set(FRESH).intersection(IMSLP):
        raise ValueError('Repeated transfer file')
    model = restore(root)
    counts = Model.load(root/'model.json')
    with archive(path) as z, (root/'fresh.csv').open('w') as stream:
        writer = csv.writer(stream,lineterminator='\n')
        writer.writerow(['id','mode','system','supported','reference','precision','recall',
                         'f1','near_f1','change_f1'])
        for i in FRESH:
            inputs,ref,warp,_,_ = load(z,'imslp',i,root/'anchors')
            supported = sum(n in DESKS for t,q,n in ref)
            for mode,notes in inputs:
                outputs = {'adaptive':p.adaptive(root/'adaptive',notes),
                           'expanded':counts.generate(root/'realize',notes,mode),
                           'hybrid':generate(model,root,notes,mode,blend=True)}
                for name,out in outputs.items():
                    writer.writerow([i,mode,name,supported,len(ref),*p.metrics(p.score(ref,out,warp))])
                    p.export(root/f'fresh-{i}-{mode}-{name}.mid',out,[])


if __name__ == '__main__':
    main(sys.argv[1],Path(sys.argv[2]))
