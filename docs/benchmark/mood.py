"""Prompt-specific orchestral palettes. No evaluation labels enter generation."""
from collections import Counter
from itertools import groupby
import re
from pathlib import Path

import pilot as p

# Section shares and register centers interpreted from Khord's written moods.
PALETTES = {
    'processional': {'Trumpet':(4,70),'Trombone':(3,54),'French horn':(3,60),'Tuba':(1,40)},
    'pastoral': {'Oboe':(3,71),'Clarinet':(3,65),'Flute':(2,77),'Bassoon':(2,51),'French horn':(1,57)},
    'chamber': {'Violin I':(3,71),'Violin II':(3,65),'Viola':(3,59),'Cello':(2,50),'Clarinet':(1,66)},
    'thin': {'Violin I':(3,70),'Viola':(1,59),'Cello':(2,50),'Clarinet':(1,65)},
    'dark': {'Cello':(3,49),'Double bass':(2,39),'French horn':(3,53),'Bassoon':(2,47),'Viola':(1,56)},
    'airy': {'Flute':(6,80),'Violin I':(2,74),'Clarinet':(2,68),'Viola':(1,61),'Cello':(1,53)},
    'bright': {'Flute':(3,80),'Oboe':(2,73),'Trumpet':(2,72),'Violin I':(3,76),
               'Violin II':(2,68),'Viola':(1,62),'Cello':(1,55)},
    'full': {'Violin I':(3,73),'Violin II':(3,67),'Viola':(3,59),'Cello':(3,51),
             'Double bass':(2,41),'French horn':(2,59),'Flute':(1,76),'Clarinet':(1,66),
             'Oboe':(1,70),'Trumpet':(1,71),'Bassoon':(1,51)}
}

# Player counts in SectionWriting.cpp desk order, excluding the counter line.
DESK_CAPACITY = (3,4,3,1,3,3,2,2,1,3,3,2,2,1)

def descriptions():
    header = Path('Source/engine/Orchestration.h').read_text()
    keys = re.search(r'enum class Mood \{([^}]+)',header)[1].split(',')
    text = re.search(r'moodDescriptions \{([^}]+)',header)[1]
    return dict(zip([k.strip() for k in keys],re.findall(r'"([^"]+)"',text),strict=True))


def condition(predictions,mood,desks,doubling):
    palette = PALETTES[mood]
    total = sum(w for w,_ in palette.values())
    used = Counter()
    plan = []
    active = [{} for _ in DESK_CAPACITY]
    for t,group in groupby(predictions,lambda item:item[0][0]):
        block = sorted(group,key=lambda item:item[0][2])
        if mood=='thin' and len(block)>3:
            block = [block[0],block[len(block)//2],block[-1]]
        occupied = set()
        for d, notes in enumerate(active):
            active[d] = {pitch: (start, stop) for pitch, (start, stop) in notes.items() if stop > t}
        for i,((_,end,q,v),prior) in enumerate(block):
            choices = []
            for name,(weight,center) in palette.items():
                d = desks.index(name)
                _,lo,hi = p.INSTR[name]
                pitches = range(lo+(q-lo)%12,hi+1,12)
                target = .65*q+.35*center
                if mood=='dark':
                    target -= 6
                if mood in ('bright','airy'):
                    target += 4
                pitch = min(pitches,key=lambda n:abs(n-target))
                deficit = weight/total*(len(plan)+1)-used[d]
                score = (min(2,deficit)*.7 + 2*prior.get(d,0)
                         -abs(center-pitch)/10 - (d in occupied)*2)
                choices.append((score,d,pitch))
            choices.sort(reverse=True)
            count = 2 if doubling and mood=='full' and i in (0,len(block)-1) else 1
            layer = 0
            for _,d,pitch in choices:
                if mood=='airy' and desks[d]=='Flute' and 68 <= pitch <= p.INSTR['Flute'][2]-12:
                    pitch += 12
                held = active[d]
                previous = held.get(pitch)
                if previous is not None:
                    if previous[0] == t or layer:
                        continue
                elif len(held) >= DESK_CAPACITY[d]:
                    continue
                held[pitch] = (t,end)
                plan.append((d,layer,t,end,pitch,max(1,v-layer*12)))
                occupied.add(d)
                used[d]+=1
                layer += 1
                if layer == count:
                    break
    return plan
