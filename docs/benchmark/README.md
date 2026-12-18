# Beyond the Promenades

For 0.3.6 see [fast passages and four new comparisons](DIALOGUE.md).

Khord 0.3.5 adds **Adaptive** in Orchestration. Use **Instrument doubling**
on and **Countermelody** off to hear the settings used here. The MIDI links
below contain Khord’s output from the original piano parts. Each track
represents a section, so choose polyphonic patches. Use the track names to
assign bass clarinet and contrabassoon where General MIDI lacks distinct programs.

## How well did the changes transfer?

On the three movements set aside for evaluation, the average exact attack
F1 rose from **16.5% to 31.0%**. Each movement has equal weight. The baseline
gives the two previous section modes the advantage of taking their higher
score separately for each movement. Adaptive used one setting throughout.

| Held-out movement and generated MIDI | Symphonic | Lyric winds | Adaptive | Adaptive with timing tolerance |
| --- | ---: | ---: | ---: | ---: |
| [Ballet of the Unhatched Chicks](midi/ballet.mid) | 8.8% | 13.7% | **14.7%** | 26.2% |
| [Limoges](midi/limoges.mid) | 20.7% | 12.8% | **30.3%** | 31.9% |
| [Catacombs](midi/catacombae.mid) | 15.2% | 7.6% | **48.0%** | 48.0% |

- **Ballet** has 348 exact matches among 2,334 reference attacks. Ornament
  timing accounts for some of the gap. Khord also misses the harp and
  celesta writing and gives too much activity to flute and upper strings.
- **Limoges** has 1,199 matches among 4,566 reference attacks. First and
  second violins account for 717 matches. Horn and trumpet exchanges are
  missing. Allowing looser timing makes little difference.
- **Catacombs** has 118 matches among 201 reference attacks. The slower
  brass writing benefits most. Khord still adds 173 unmatched attacks,
  including extra reed layers.

The four movements below informed development. Their average improved
from 22.8% to 54.4%. These figures overestimate what to expect on new music.

| Development movement and generated MIDI | Symphonic | Lyric winds | Adaptive |
| --- | ---: | ---: | ---: |
| [Gnomus](midi/gnomus.mid) | 15.5% | 20.6% | **53.1%** |
| [The Old Castle](midi/il-vecchio-castello.mid) | 15.7% | 17.8% | **53.9%** |
| [Tuileries](midi/tuileries.mid) | 20.8% | 23.9% | **52.6%** |
| [Bydło](midi/bydlo.mid) | 28.8% | 13.6% | **58.1%** |

## What changed

Adaptive reads note attacks, durations, registers and velocity. A moving
window of bass attacks distinguishes a repeated pedal from a moving line.
A dominant repeated low pitch can make an alto saxophone available for a
solo above cello. Short low octaves can go to bass clarinet, bassoon and
low strings. Divided strings support midrange chords. In predominantly
sustained writing, low brass take the place of harp. These choices are
heuristics and can miss a solo or change colour between attacks.

The engine receives only notes, tick resolution and options. It has no
title lookup, melody fingerprint, score template or movement-specific
timeline. Selection of the available instruments uses the overall sketch,
so a short excerpt can give different results from a complete movement.

## Checks for dependence on the input files

Doubling the piano resolution from 384 to 768 ticks per quarter and scaling
every start and release produced the same seven arrangements when converted
back to beats. Transposing each input by −2, −1, +1 and +2 semitones, then
undoing the pitch shift only for scoring, changed the exact F1 by at most
2.7 percentage points. The held-out ranges were 14.1–14.6% for Ballet,
29.2–30.4% for Limoges and 47.0–49.2% for Catacombs. Some movement is
expected because instrument limits remain fixed.

## Measurement

[Full results with counts, precision and recall](results.csv)

The baseline is revision 5f2ee7c. The Adaptive implementation was committed
as 6eb96c1 before the three held-out arrangements were scored. Input
alignment and track names were checked in advance for all movements.
No further tuning used the three held-out scores.

One exact match requires the same instrument section, MIDI pitch and
attack tick. Repeated notes count separately. Precision divides matches
by output attacks and recall divides matches by reference attacks.
F1 equals twice the matches divided by the sum of output and reference
attacks. The optional tolerance allows a difference of 1/8 of a quarter
note in either direction, matching each attack at most once. The two old
modes and Adaptive use identical alignment. Timpani and other pitched
instruments count. Unpitched percussion is excluded. Combined trombone
and tuba staves are treated as one category where they occur.

The benchmark compares against Dario Galimberti's MIDI interpretation
of Ravel's orchestration. It measures pitch, timing and section assignment.
It cannot grade musical quality, dynamics, articulation, phrase shape or
sound-library realism. All seven pieces come from the same suite.

## Reproduce locally

Use the [Mutopia piano archive](https://www.mutopiaproject.org/ftp/MussorgskyM/pictures-at-an-exhibition/pictures-at-an-exhibition-mids.zip)
and obtain the orchestral files for numbers 1, 2, 3, 4, 5 and 7 from
[Galimberti's sequences at Kunst der Fuge](https://www.kunstderfuge.com/mussorgsky.htm).
Save those as 1.mid, 2.mid, 3.mid, 4.mid, 5.mid and 7.mid in a local
reference directory. The script checks the reference hashes and reads
the local files offline. The orchestral files are excluded from this repository.

With a C++17 compiler, Python 3 and the optional Mido 1.3.3 installed,
run from the repository root.

```sh
c++ -O2 -std=c++17 -ISource docs/benchmark/arrange.cpp \
    Source/engine/Orchestration.cpp Source/engine/SectionWriting.cpp \
    -o /tmp/khord-compare
python3 docs/benchmark/compare.py /tmp/khord-compare \
    /path/to/pictures-at-an-exhibition-mids.zip /path/to/references
```

The benchmark adapter calls the same offline arranger as the plug-in.
It checks instrument ranges, channel capacity, note lengths, velocities
and repeated pitches. The example MIDI writer used those generated
notes and the piano tempo and meter map. Reopening the seven MIDI files
confirmed the section names, programs, starts, releases, pitches and velocities.

The [comparison script](compare.py) alone handles edition differences.
It extracts each reference movement by its start and end in quarter notes.
The Old Castle contains an extra three beats in the reference starting
near piano beat 53.5. Ballet has a two-beat lead-in in the piano edition
and an additional four beats near its ending. These offsets affect scoring
only. A difference in the treatment of ornaments or repeated closing chords
can still lower the reported score.

## Credits

The seven Adaptive MIDI adaptations are shared under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
The piano source is Modest Mussorgsky’s *Pictures at an Exhibition*,
Pavel Lamm edition, maintained by Knute Snortum,
[Mutopia-2016/12/31-475](https://sca.uwaterloo.ca/Mutopia/cgibin/piece-info.cgi?id=475).
Changes include note selection, redistribution, octave placement, doubling,
instrumentation, attack timing and dynamics.

## Installer verification

All seven test suites passed on each platform in the
[0.3.5 build](https://github.com/ThePaulin/Khord/actions/runs/50363215878).
Setup installed the Windows VST3 into an isolated folder. The job verified
the module, metadata and license files against the build. Six local engine
suites passed. An additional 20,000-note Adaptive test passed under
UndefinedBehaviorSanitizer at 1, 480 and 32,767 ticks per quarter.
Cubase testing remains with the project owner.
