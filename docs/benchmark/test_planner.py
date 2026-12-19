import csv
import tempfile
import unittest
from collections import Counter
from pathlib import Path

import pilot as p
from planner import DESKS, Model, phrases, rhythm_plan
from onset_bound import bound
from train import TEST, TRAIN

ROOT = Path('build/planner')


class PlannerTest(unittest.TestCase):
    def test_chord_layers(self):
        import json
        from chord_style import describe, layers
        notes = [(0,24,pitch,72) for pitch in (60,64,67)]
        rows = {'0':{'0/72/0':11,'2/48/2':15,'0/60/25':99}}
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for votes in (3,4):
                examples = [(describe(notes),int(i<votes)) for i in range(5)]
                (root/'style.json').write_text(json.dumps([examples,rows]))
                out = list(layers(root,notes))
                self.assertEqual(len(out),2 if votes==4 else 0)
                self.assertTrue(all(layer and t<end for _,layer,t,end,_,_ in out))

    def test_sustained_voices(self):
        from voice_context import contexts, estimates
        notes = [(0,768,48,80),(384,600,60,80),(390,500,72,80)]
        keys = list(contexts(notes))
        self.assertEqual(keys[1][0],str((15,1,1)))
        self.assertEqual(keys[2][0],str((18,2,0)))
        self.assertEqual(list(estimates({},notes)),[{}, {}, {}])

    def test_brass(self):
        from brass import confidence, describe, brass_plan, BRASS
        from transfer import IMSLP
        self.assertTrue(set(BRASS).isdisjoint(IMSLP))
        block = [(0,384,q,75) for q in (48,60,67)]
        examples = [(describe(block),1)]*5
        self.assertEqual(confidence(examples,block),1)
        self.assertEqual(confidence(examples,block[:1]),0)
        self.assertEqual(len(brass_plan({},block)),3)

    def test_brass_timing(self):
        from brass import onset_offset, timing_keys, brass_plan
        note = (0,96,60,80)
        rows = {key:{'2':20,'0':5} for key in timing_keys(note)}
        self.assertEqual(onset_offset(rows,note,0),2)
        rows = {key:{'2':20,'0':20} for key in timing_keys(note)}
        self.assertEqual(onset_offset(rows,note,2),0)
        rows = {key:{'-4':20} for key in timing_keys(note)}
        rows['10'] = {'0/0/0':10}
        self.assertEqual(brass_plan(rows,[note])[0][2],0)

    def test_brass_selection(self):
        import json
        from brass import choose_neighbors, BRASS
        examples, _, k = json.loads((ROOT/'brass.json').read_text())
        self.assertEqual(sum(label for _,label in examples),len(BRASS))
        self.assertEqual(choose_neighbors(examples),k)
        self.assertEqual(choose_neighbors(list(reversed(examples))),k)

    def test_intervals(self):
        from intervals import anchors, proposals, augment
        notes = [(0,384,60,80),(192,384,67,80)]
        _,end,_,_,keys = next(anchors(notes,'full'))
        self.assertEqual(end,192)
        rows = {keys[0]:[100,[[20,73,2,4],[30,200,3,4]]]}
        events = list(proposals(rows,notes,'full'))
        self.assertEqual(len(events),1)
        self.assertEqual(augment([],events*2,.1),[(4,0,73,192,62,80)])
        self.assertEqual(augment([],events,.2),[])

    def test_timing(self):
        from timing import retime
        notes = [(0,96,60,80),(100,192,61,80),(200,288,62,80)]
        plan = [(4,0,*note) for note in notes]
        rows = {str((4,)):{'2':30}}
        self.assertEqual(retime(rows,notes,plan),plan)
        self.assertEqual([e[2] for e in retime(rows,notes,plan,learned=True)],[0,102,200])
        self.assertEqual(retime(rows,notes[:2],plan[:2]),rhythm_plan(plan[:2],False))

    def test_handoff(self):
        notes = [(0,384,60,90),(3072,3456,60,90)]
        self.assertEqual(len(list(phrases(notes))),2)
        model = Model()
        labels = {(0,60):{'Flute'},(32,60):{'Cello'}}
        model.process(notes,'full',labels=labels,warp=lambda t:t)
        self.assertEqual(model.rows['full','top','handoff','Flute',0,3]['Cello/0'],1)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/'model.json'
            model.save(path)
            frozen = Model.load(path)
            self.assertEqual(frozen.rows,model.rows)
            frozen.process(notes,'full')
            self.assertEqual(frozen.rows,model.rows)

    def test_rhythm(self):
        desk = DESKS.index('Violin I')
        plan = [(desk,0,5,384,67,80),(desk,0,98,110,69,70)]
        self.assertEqual(rhythm_plan(plan), [(desk,0,0,192,67,80),
                         (desk,0,96,110,69,70),(desk,0,192,384,67,64)])

    def test_register(self):
        model = Model()
        for pitch, desk in [(60, 'Viola'), (67, 'Flute')]:
            note = [(0,384,pitch,80)]
            for _ in range(20):
                model.process(note,'full',labels={(0,pitch):{desk}},warp=lambda t:t)
        for pitch, desk in [(60, 'Viola'), (67, 'Flute')]:
            plan = model.process([(0,384,pitch,80)],'full')
            self.assertEqual(DESKS[plan[0][0]], desk)

    def test_onset_bound(self):
        ref = [(10,60,'Viola'), (10,72,'Flute'), (20,48,'Cello')]
        self.assertAlmostEqual(bound([(0,384,60,80)], ref, lambda t:t+10), 4/5)

    def test_realization(self):
        model = Model.load(ROOT/'model.json')
        notes = [(i*384,(i+1)*384,k,80) for i in range(12) for k in (48,52,55)]
        for mode in ('full','chords'):
            outputs = []
            for light,doubling,counter in [(False,True,False),(True,False,True)]:
                out = model.generate(ROOT/'realize',notes,mode,light,doubling,counter)
                outputs.append(out)
                self.assertTrue(out)
                self.assertEqual(any(n=='English horn' for n,*_ in out),counter)
                for name,program,t,end,pitch,v in out:
                    patch,low,high = p.INSTR[name]
                    self.assertEqual(program,patch)
                    self.assertTrue(low<=pitch<=high and end>t and 1<=v<=127)
                with tempfile.TemporaryDirectory() as tmp:
                    p.export(Path(tmp)/'score.mid',out,[])
            self.assertNotEqual(*outputs)

    def test_split(self):
        self.assertFalse(set(TEST)&set(TRAIN['bouliane']))
        with (ROOT/'manifest.csv').open() as f:
            rows = list(csv.DictReader(f))
        self.assertEqual(len(rows),len({(r['folder'],r['id']) for r in rows}))
        self.assertEqual(Counter(r['split'] for r in rows)['test'],16)
        with (ROOT/'scores.csv').open() as f:
            scores = list(csv.DictReader(f))
        self.assertEqual(len({(r['id'],r['mode'],r['system']) for r in scores}),96)


if __name__ == '__main__':
    unittest.main()
