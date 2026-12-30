"""Prompt retrieval against annotated orchestral scores of unrelated works."""
import csv
import sys
from collections import Counter,defaultdict
from pathlib import Path
from statistics import mean

import pilot as p
from planner import Model
from mood import descriptions
from rotate import archive

HERE = Path(__file__).resolve().parent
# Same reductions crossed with every prompt. None is a reference arrangement.
INPUTS = [('bouliane',i) for i in (0,8,10,15,18,26,32,36)] + [('imslp',i) for i in (0,3,4,9)]
HOLDOUT = [('imslp',i) for i in (11,16,23,25,26,28,50,56,58,63,71,86)]
WEIGHTS = dict(instruments=.25, families=.15, register=.2, spacing=.15,
               span=.1, density=.1, doubling=.05)


def family(name):
    if name in ('Violin I','Violin II','Viola','Cello','Double bass'):
        return 'strings'
    if name in ('Trumpet','French horn','Trombone','Tuba'):
        return 'brass'
    if name in ('Flute','Piccolo','Oboe','English horn','Clarinet','Bass clarinet','Bassoon','Contrabassoon'):
        return 'winds'
    return name


def profile(events):
    # The reference reader supplies attacks, so compare onset voicings on both sides.
    bins = {key:Counter() for key in WEIGHTS}
    groups = defaultdict(list)
    for t,q,name in events:
        bins['instruments'][name] += 1
        bins['families'][family(name)] += 1
        bins['register'][q//6] += 1
        groups[round(t/p.GRID)].append(q)
    if not groups:
        raise ValueError('Empty arrangement')
    for pitches in groups.values():
        pitches.sort()
        bins['density'][min(8,len(pitches))] += 1
        bins['span'][min(8,(pitches[-1]-pitches[0])//6)] += 1
        bins['doubling'][len(set(q%12 for q in pitches))<len(pitches)] += 1
        for a,b in zip(pitches,pitches[1:]):
            bins['spacing'][min(6,(b-a)//3)] += 1
    if not bins['spacing']:
        bins['spacing']['solo'] = 1
    return {k:{n:v/sum(row.values()) for n,v in row.items()} for k,row in bins.items()}


def centroid(profiles):
    # Each work counts once, regardless of length.
    return {k:{n:mean(r[k].get(n,0) for r in profiles)
               for n in set().union(*(r[k] for r in profiles))} for k in WEIGHTS}


def compare(a,b):
    return {k:sum(min(v,b[k].get(n,0)) for n,v in a[k].items()) for k in WEIGHTS}


def classify(query,groups):
    scores = {}
    for label,center in groups.items():
        parts = compare(query,center)
        scores[label] = sum(parts[k]*w for k,w in WEIGHTS.items())
    best = max(scores.values())
    winners = [k for k,s in scores.items() if abs(s-best)<1e-10]
    return winners[0] if len(winners)==1 else 'tie',scores


def sounding_profile(notes):
    """Time-weighted histogram of concurrent notes, including interior rests."""
    changes = Counter()
    for start, end, *_ in notes:
        changes[start] += 1
        changes[end] -= 1
    ticks = sorted(changes)
    if not ticks or ticks[-1] == ticks[0]:
        raise ValueError('Expected a nonempty score')
    count = 0
    bins = Counter()
    for start, end in zip(ticks, ticks[1:]):
        count += changes[start]
        bins[min(count, 16)] += end-start
    elapsed = ticks[-1] - ticks[0]
    return {count: duration / elapsed for count, duration in bins.items()}


def sounding_centroid(profiles):
    return {count: mean(row.get(count, 0) for row in profiles)
            for count in set().union(*profiles)}


def sounding_overlap(notes, center):
    return sum(min(value, center.get(count, 0))
               for count, value in sounding_profile(notes).items())


def references(z, *, sounding=False):
    with (HERE/'mood-references.csv').open() as stream:
        rows = list(csv.DictReader(stream))
    catalog = descriptions()
    groups = defaultdict(list)
    seen = set(INPUTS+HOLDOUT)
    for row in rows:
        key = row['folder'],int(row['id'])
        if key in seen or row['mood'] not in catalog:
            raise ValueError(row)
        seen.add(key)
        events = p.read(z,key[1],'orch',key[0],durations=sounding,clip_ends=sounding)[0]
        groups[row['mood']].append(sounding_profile(events) if sounding else profile(events))
    return groups


def evaluate(path,root):
    model = Model.load(root/'mood.json')
    prompts = descriptions()
    with archive(path) as z, (root/'mood.csv').open('w') as stream:
        groups = references(z)
        centers = {k:centroid(v) for k,v in groups.items()}
        sustained = {k:sounding_centroid(v) for k,v in references(z, sounding=True).items()}
        correct = []
        for label,profiles in groups.items():
            for j,query in enumerate(profiles):
                others = dict(centers)
                others[label] = centroid(profiles[:j]+profiles[j+1:])
                correct.append(classify(query,others)[0]==label)
        print('reference leave-one-out',sum(correct),len(correct))
        writer = csv.writer(stream,lineterminator='\n')
        writer.writerow(['split','folder','id','mode','prompt','description','nearest','correct',
                         'overlap','margin',*WEIGHTS,'sounding_density'])
        for folder,i in INPUTS+HOLDOUT:
            split = 'validation' if (folder,i) in HOLDOUT else 'development'
            piano = p.read(z,i,'solo',folder)[0]
            for mode,notes in [('full',piano),('chords',p.chords(piano))]:
                for label,center in centers.items():
                    out = model.generate(root/'realize',notes,mode,mood=label)
                    p.export(root/f'mood-{folder}-{i}-{mode}-{label}.mid',out,[])
                    query = profile((t,q,n) for n,_,t,end,q,v in out)
                    nearest,scores = classify(query,centers)
                    margin = scores[label]-max(v for k,v in scores.items() if k!=label)
                    writer.writerow([split,folder,i,mode,label,prompts[label],nearest,int(nearest==label),
                                     scores[label],margin,*compare(query,center).values(),
                                     sounding_overlap(((t,e) for _,_,t,e,_,_ in out), sustained[label])])


if __name__ == '__main__':
    evaluate(sys.argv[1],Path(sys.argv[2]))
