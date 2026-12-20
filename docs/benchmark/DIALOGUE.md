# Adaptive 0.3.6 in fast passages

Choose **Adaptive** with **Instrument doubling** on and **Countermelody**
off. The six MIDI links below contain Khord arrangements of the piano score.
Use polyphonic section patches. Each track has a General MIDI program and a
section name. The music starts on the piano edition’s timeline.

## What changed

Adaptive follows short attacks separately from held notes. It uses the gap
to the next attack, the size and register of the current chord, and the
contour of recent attacks. The time thresholds scale with the MIDI resolution.

- A brief high pickup can go to flute. A nearby high chord can pass to
  reeds with harp doubling. A lower answer loses the harp and plays softer.
- A repeated midrange chord can move to horns. A short lower reply to
  an upper chord can go to cello with optional horn reinforcement.
- A rising leap or repeated pulse can exchange the lead between strings
  and winds. The balance persists through adjacent moving chords. A gap
  longer than half a quarter resets that choice.
- Short block sequences retain their source register so the leap survives
  voice leading. Longer block progressions still use the joint octave search.

These decisions use note events and ticks per quarter. Titles, bar numbers,
reference parts and edition offsets are unavailable to the arranger.

## Development results

| Piano input and generated MIDI | Exact F1 before → after | Section changes before → after |
| --- | ---: | ---: |
| [Ballet of the Unhatched Chicks](midi-036/ballet.mid) | 14.7% → 28.7% | 16.7% → 18.1% |
| [Limoges](midi-036/limoges.mid) | 30.3% → 33.7% | 6.2% → 7.3% |

In Ballet, listen for the difference between upper calls and lower replies.
Khord gained 129 matching harp and 126 matching oboe attacks. In Limoges,
listen for the shorter lower answers. Khord gained 89 matching horn and
80 cello attacks while losing 46 oboe attacks. The low section-change score
shows how often the exchanges still differ from Ravel’s.

The [original seven movements](README.md) also served as regression checks.
Tuileries lost 40 matches and dropped from 52.6% to 50.0%, mainly where the
new gestures displace winds. The other four changed by less than 0.1
percentage point each. See [all counts and scores](dialogue.csv).

## Four movements held out until the engine was frozen

| Piano input and generated MIDI | Exact F1 before → after | Section changes before → after |
| --- | ---: | ---: |
| [Samuel Goldenberg and Schmuÿle](midi-036/two-jews.mid) | 27.8% → 28.7% | 17.4% → 18.0% |
| [Cum Mortuis in Lingua Mortua](midi-036/promenade-6.mid) | 16.1% → 18.2% | 24.8% → 27.0% |
| [Baba Yaga](midi-036/baba.mid) | 30.3% → 30.5% | 29.1% → 28.7% |
| [The Great Gate of Kiev](midi-036/great-gate.mid) | 19.6% → 19.6% | 18.8% → 18.8% |
| Equal-weight mean | **23.4% → 24.2%** | **22.5% → 23.1%** |

The main gain was fewer extra attacks. Goldenberg kept 557 matches and
removed 130 attacks. Adaptive reserves its trumpet slot for bass clarinet,
missing the reference’s 520 trumpet attacks. Cum Mortuis gained two matches
with 594 fewer attacks. Its repeating upper string texture remains difficult.
Baba Yaga lost 16 matches, including 18 clarinet attacks, and its section
changes were slightly less accurate. Great Gate kept the same exact score.
The dense divided strings in that finale exceed what the current scoring
rules infer from the piano.

## How to interpret the numbers

The engine was frozen at 4bf1f4c before retrieving the four new references.
The baseline was 5d241fb. Both used identical inputs and settings. The
[attack measurement](README.md#measurement) requires the section, pitch and
attack time to agree with Dario Galimberti’s MIDI realization of Ravel.
F1 balances missed and extra events. All movements belong to one suite.
Dynamics, releases, phrasing and perceived sound quality are outside this test.

The additional section-change measure is exploratory. For each adjacent
pair of quarter-note intervals containing attacks in both, record which
sections began or stopped attacking. Match the boundary, section and
direction, then compute F1. This ignores sustained sound, changes within
a quarter, and transitions across silence. It measures one aspect of
dialogue and cannot distinguish a prominent solo from a quiet doubling.

The [offline comparison](dialogue.py) aligns the piano and reference using
pickups, meter changes and extra bars. The combined final movements split
at reference quarter 476. Divided and pizzicato violin tracks count under
their respective sections. The last bars of Great Gate have different
lengths and ornament timing, so exact alignment is approximate there.
The script applies the same offsets after both arrangements are complete.

## Reproduction and checks

Follow the [source and compiler instructions](README.md#reproduce-locally)
at each revision, keeping the two executables. Include numbers 6, 8 and 9
from [Kunst der Fuge](https://www.kunstderfuge.com/mussorgsky.htm) alongside
the previous six files, named 6.mid, 8.mid and 9.mid. Run from the newer tree.

```sh
python3 docs/benchmark/dialogue.py /tmp/khord-035 /tmp/khord-036 \
    /path/to/pictures-at-an-exhibition-mids.zip /path/to/references
```

Doubling the timebase and scaling every note from 384 to 768 ticks per
quarter preserved all eleven arrangements. With transpositions of one
and two semitones in each direction, scoring after undoing each shift gave
27.7–29.5% for Ballet and 33.2–34.3% for Limoges. Instrument ranges stay fixed.
All six MIDI files were reopened and checked against the generated section,
program, pitch, start, release and velocity for every note.

## Credits

These six MIDI adaptations of Modest Mussorgsky’s *Pictures at an Exhibition*
use the Pavel Lamm edition maintained by Knute Snortum,
[Mutopia-2016/12/31-475](https://sca.uwaterloo.ca/Mutopia/cgibin/piece-info.cgi?id=475).
They are distributed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
Khord changed instrumentation, note selection, octave placement, timing,
doubling and dynamics. The orchestral comparison files remain external.

## Verification

All six local suites passed. A separate 20,000-note stress check passed
under UndefinedBehaviorSanitizer at 1, 480 and 32,767 ticks per quarter.
The [Windows and Linux builds](https://github.com/ThePaulin/Khord/actions/runs/50369350546)
passed their tests and isolated installer checks. Cubase testing remains
with the project owner.
