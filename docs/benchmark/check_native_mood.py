"""Compare exact MIDI event plans for the complete mood benchmark."""
import csv
import io
import subprocess
import sys
from pathlib import Path

import pilot as p
from mood import PALETTES, descriptions
from mood_eval import INPUTS, HOLDOUT
from planner import Model
from rotate import archive

root = Path(sys.argv[2])
model = Model.load(root/'mood.json')
ids = list(descriptions())
with archive(sys.argv[1]) as z:
    for folder,index in INPUTS+HOLDOUT:
        notes = p.read(z,index,'solo',folder)[0]
        for mode,source in [('full',notes),('chords',p.chords(notes))]:
            for mood in PALETTES:
                header = f'{ids.index(mood)} {int(mode=="chords")}\n'
                data = header + ''.join('%d %d %d %d\n'%n for n in source)
                csv_text = subprocess.check_output([root/'native-mood'],input=data,text=True)
                actual = [(n,*map(int,fields)) for n,*fields in csv.reader(io.StringIO(csv_text))]
                expected = model.generate(root/'realize',source,mode,mood=mood)
                if actual != expected:
                    raise AssertionError((folder,index,mode,mood,len(actual),len(expected),
                                          next(((a,b) for a,b in zip(actual,expected) if a!=b),None)))
print('384 native arrangements match the Python event plans')
