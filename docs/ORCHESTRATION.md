# Hearing the difference

Import the same three chords in Orchestration or play them into chord history.
Start with Doubling and Countermelody off. Use a fresh sketch so that existing
lane edits do not mask the regenerated parts. Each column lasts one quarter
note. MIDI 60 is middle C.

| Input or generated line | Dm9 | G9 | Cmaj9 |
| --- | --- | --- | --- |
| Input from bottom to top | 50 53 57 60 64 | 43 47 50 53 57 | 48 52 55 59 62 |
| Chamber upper three, highest first | 76 72 65 | 69 65 59 | 74 71 64 |
| Expansive upper three, highest first | 76 65 60 | 81 65 59 | 74 64 59 |
| Jazz trumpet | 64 | 69 | 62 |
| Jazz clarinet | 60 | 59 | 59 |
| Jazz horn | 53 | 53 | 52 |
| Jazz double bass | 38 | 43 | 36 |

Solo the clarinet and horn in turn. C resolves to B as F holds, then F
resolves to E as B holds. The trumpet carries the ninth of each chord.
Turn on Doubling to reinforce the clarinet with viola. The optional flute
answers on offbeats and can rest when no clear pitch fits.

## Musical basis

- [Rimsky-Korsakov, Principles of Orchestration, chapter III](https://www.gutenberg.org/files/33900/33900-h/33900-h.htm)
  describes spacing large chords like the harmonic series. The first partials
  are separated by an octave, fifth, fourth and progressively smaller steps.
  Expansive gives the bass room and spreads the upper voices beyond an octave.
  Chamber brings the upper voices together while still discouraging low clusters.
- [Evan Rogers, Big Band Arranging, Voicings](https://www.evanrogersmusic.com/blog-contents/big-band-arranging/voicings-part1)
  discusses register problems in close writing and opening a chord by dropping
  voices. Khord tries both inner assignments in playable octaves. The search
  can produce a dropped voice without imposing a fixed drop pattern.
- [Robert Hutchinson, Jazz Chord Voicings](https://musictheory.pugetsound.edu/mt21c/JazzChordVoicings.html)
  explains guide-tone motion. Jazz gives inner movement extra weight so a
  common tone can remain in the same instrument.

## Scope and verification

All three modes use only sounding input pitch classes. At each attack they
choose up to two inner notes, then score ordered positions by register,
spacing, prior motion and retention of held notes. A rest resets the principal
voices. The spacing thresholds and register targets are musical preferences.
The instrument ranges and ordering constrain the principal search. Doublings
are fitted separately and may collapse to unison. Manual instrument changes
refit individual parts and can change the ordering.

Bass-relative ranking works best on root-position chords. Inversions, pedal
bass and ambiguous extensions can change which tones survive a reduction.
The engine does not infer missing extensions, analyze future phrases, model
breath or bow changes, or predict the balance of a particular sample library.
The original six moods retain their existing behavior.

All six local engine suites passed. Orchestration tests cover the progression
above, independent release, noncrossing parts, range, velocity association,
countermelody collisions and 117 transpositions of a cluster per new mood.

## Piano reductions

[Listen to the generated MIDI examples](examples/README.md). To reproduce
the comparison, load the individual piano MIDI files from the
[Mutopia collection](https://sca.uwaterloo.ca/Mutopia/cgibin/piece-info.cgi?id=475).
Start with a fresh sketch and leave Countermelody off.

| Piano input | Mood and doubling | Reference cue | Khord 0.3.3 output |
| --- | --- | --- | --- |
| promenade-1.mid | Processional brass, on | Measures 1–2, solo trumpet | Trumpet alone for 13 attacks over 11 beats |
| Same | Same | Measures 3–4, brass response | Three trumpets and three horns above trombone and tuba. The melody horn rests on the high F |
| Same | Same | Measure 9, string entry | Two violins, viola, cello and double bass enter at beat offset 44 |
| promenade-2.mid | Pastoral winds, off | Measures 1–2, horn solo | All 13 attacks on horn alone |
| Same | Same | Measures 3–4, bassoon with upper reeds | Bassoon repeats the 13-note theme under oboe and two clarinets |
| Same | Same | Measures 5–8, return and change of colour | Horn returns. Three flutes play 11 chords over clarinet and bassoon beginning at beat offset 33 |

Reference cues come from the piano and orchestral score comparisons in
[Orchestra Sounds, Promenade I opening](https://orchestrasounds.com/2014/01/22/what-would-ravel-do-part-1/),
[the first string entry](https://orchestrasounds.com/2014/02/04/what-would-ravel-do-part-2/)
and [Promenade II](https://orchestrasounds.com/2014/03/11/what-would-ravel-do-part-4/).
These excerpts informed the design. They are not an independent test of
similarity on unfamiliar pieces.

### What the engine listens for

- In the two piano modes, attacks within 1/32 of a quarter note are grouped
  unless separated by a release. A piano reduction gets a strong preference
  for the written octave. Each new attack uses the top three voices and
  bass when available. A fifth line can carry additional harmony.
- Processional leaves exposed melody to trumpet. Horns reinforce chords and
  leave the top of the trumpet range clear. A sustained deep octave below
  moving harmony cues strings. A later dense chord higher in the register
  can bring brass back over the strings with doubling enabled.
- Pastoral assigns single lines to horn. With other parts sounding, the low
  line belongs to bassoon. A high right-hand chord with four voices spanning
  an octave over a separate bass cues three flutes and a lower clarinet.
  A note already sounding can finish in its original instrument.
- Selection uses the piano notes, without checking file names, measure
  numbers or a stored copy of either theme. Instrument changes have separate
  editing and routing slots. Reset edited lanes before comparing new choices.

### Evidence and limits

With the same piano pitches, onset ticks and release ticks, at least one
generated part retained 70 of 70 notes through measure 4 of Promenade I
and 131 of 131 through measure 8 of Promenade II. Across both complete
movements the counts were 607 of 675 and 195 of 213 respectively.
These counts measure retention of piano events. They do not grade orchestral
similarity, include extra doublings in the numerator or assess sound quality.

The match is partial. Ravel adds a fourth horn, introduces supporting winds
in Promenade I and changes the bass colours again late in Promenade II.
Khord simplifies these passages. It cannot recover erased orchestral detail
from piano alone. Dense writing, sustained pedal, rolled chords and inner
melodies can change the inferred roles. No articulation or expression
controllers are generated. The instrument library and mix affect the result.

All six local engine suites passed. A 20,000-note overlapping sketch passed
range and single-line timing checks under UndefinedBehaviorSanitizer across
all five added moods. AddressSanitizer stalled locally and was stopped.

[Installer verification for fe7e63e](https://github.com/ThePaulin/Khord/actions/runs/50356974235)
passed all seven test suites on Windows x64, macOS universal and both
Linux architectures. The Windows job ran Setup into an isolated location
and compared the installed module, metadata and licenses with the build.
The project owner handles Cubase checks. No Cubase result is recorded for
this version.

## Section writing in 0.3.4

Select **Symphonic** for Promenade I and **Lyric winds** for Promenade II.
Start with **Instrument doubling** on and **Countermelody** off. Each
track represents a section. Use a polyphonic patch or split the chord
between players in the DAW. The earlier two piano modes remain available
when separate monophonic lines are preferable.

[Play the examples](examples/README.md). The same eight D minor progression
chords also demonstrate how dynamics affect a sketch without an independent
melody. For sequences of simultaneous, non-overlapping three- or four-note
chords with matched endings, Symphonic starts with the open search and
Lyric winds starts with the close search. The upper velocity in Symphonic
selects strings below 80, adds reeds from 80 and allows brass from 100.
The doubling switch controls reinforcements.

For more complex piano writing, the arranger reads sustained notes, register,
density and octave spacing. Symphonic uses the opening solo register to
adjust transition thresholds within three semitones. A deep octave can bring
in strings, and a rising chord can expand the ensemble. Shorter wind answers
make room between fuller statements. A returning brass chorale can grow
into high winds over divisi strings. Exact quarter-note wind and brass attacks
release one sixth of a beat early in this style. Lyric winds keeps the input
releases and distinguishes a lower pedal beneath moving harmony from a pair
of sustained upper notes. The latter can pass to violins while the clarinets
move independently.

### Comparison with Ravel's instrumentation

The complete first and second Promenades were compared with Dario
Galimberti’s MIDI transcription of [Mussorgsky, orchestrated by Maurice
Ravel](https://www.kunstderfuge.com/mussorgsky.htm), orchestral files
1 and 2. Only the Mutopia piano MIDI goes into the engine. These reference
pieces informed the rules and are development examples.

| Movement and mode | Reference attacks | Matched | Extra | Precision | Recall | F1 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| I · Processional brass | 1,616 | 621 | 746 | 45.4% | 38.4% | 41.6% |
| I · Symphonic | 1,616 | 1,303 | 354 | 78.6% | 80.6% | 79.6% |
| II · Pastoral winds | 244 | 155 | 47 | 76.7% | 63.5% | 69.5% |
| II · Lyric winds | 244 | 231 | 9 | 96.2% | 94.7% | 95.5% |

Each match requires the same instrument section, exact sounding MIDI pitch
and onset in quarter-note units. Unisons are counted with multiplicity.
Tuba and trombones share a category because the transcription combines
them. The reference has a ten-beat lead-in. The comparison covers 139 and
66 quarter notes respectively, excluding the following movements. Precision
is the matched fraction of generated attacks, recall is the matched fraction
of reference attacks, and F1 is their harmonic mean.

Of matched attacks, 78.5% of Symphonic releases and 86.1% of Lyric winds
releases are within 1/16 of a quarter note of the corresponding reference.
The earlier modes scored 31.9% and 91.6% on that measure. Lyric winds matches
many more attacks, with a smaller fraction of their releases this close.

The figures measure symbolic orchestration. Differences remain audible in
principle even for matching pitches. Symphonic omits the dedicated piccolo
and bass clarinet lines, some divisi and section exchanges differ, and the
engine does not model bowings, mutes, expression curves or sample balance.
This comparison cannot establish a perceptual match or predict accuracy on
unrelated pieces. No reference MIDI is bundled with the plug-in.

### Repeating the comparison

The optional [comparison script](examples/compare_promenades.py) uses
Python and Mido 1.3.3. Supply the two Galimberti files locally. The script
checks their hashes before applying the staff mapping. It reads the four
example MIDIs and makes no network requests.

```sh
python3 docs/examples/compare_promenades.py path/to/first.mid path/to/second.mid
```

In separate perturbation checks, transposing the source up and down one
and two semitones and reversing the shift for scoring gave 78.3–79.5% F1
on I and 94.7–95.9% on II. A timing test delayed attacks and shortened
releases independently by up to 22 ticks at 384 PPQ and varied velocities
by up to five. Comparing against the original rhythmic grid preserved the
two baseline F1 scores. This checks assignment stability with small timing
differences. Larger rolls, legato overlaps and pedal-heavy performances can
produce different results.

Six local suites passed. Both modes also passed the 20,000-note stress
check with UndefinedBehaviorSanitizer at 1, 480 and 32,767 PPQ. It checked
pitch ranges, velocity, positive duration, unique slots and same-key overlaps.

[0.3.4 build and installer checks](https://github.com/ThePaulin/Khord/actions/runs/50360611462)
passed all seven suites on each of Windows x64, universal macOS, Linux
x86-64 and Linux ARM64 at revision 926a176. Windows Setup passed the
isolated installation and file comparison. These results exclude Cubase.

## Adaptive orchestration in 0.3.6

[Fast passages and section dialogue](benchmark/DIALOGUE.md) includes
six playable examples, the four new evaluation movements and regressions.

## Planned model-based orchestration mode

The project owner tested a small learned orchestration planner, reported
improvements over Adaptive, and approved continuing in this direction.
The planner is a planned, selectable alternative to Adaptive on the
Orchestration page.

The pilot trained a compact statistical model from scratch on paired
piano and orchestral MIDI from the Liszt reductions in the Projective
Orchestral Database. It learned which sections carry an input note
from its register, musical role, local texture, melodic contour, and
recent section assignment. Training used seven Beethoven symphonies
and held out Nos. 1 and 5 in full. [Projective Orchestral Database](https://qsdfo.github.io/LOP/database.html)

| Input | Exact attack F1, Adaptive → planner | Section-change F1, Adaptive → planner |
| --- | ---: | ---: |
| Full piano reduction | 9.42% → 13.38% | 23.60% → 27.56% |
| Inferred block chords | 2.14% → 2.54% | 2.89% → 4.94% |

Section-change F1 measures agreement on when a section starts or
stops attacking between adjacent beats. Both inputs improved on this
measure in both works. The chord-only scores remain low, and the
pilot used one composer, two test works, and no blind listening.
These results depend on edition alignment and measure agreement with
a reference score. Listener preference and transfer to other
orchestrators still need testing.

Build on the small planner first. Extend its context across phrases so
it can choose lead and supporting sections, register, doublings,
density, and handoffs. With a full piano reduction, carry the source
rhythm and lines into the score. With chord history or block chords,
use the supplied harmony and a selected mood to guide playable
textures. The same progression can support several valid arrangements.
Khord's existing voicing and section-writing rules should realize
and validate the plan as editable MIDI.

Before expanding the corpus, rotate complete held-out works and
compare the planner with a deliberately shuffled-pair training run as
well as Adaptive. For broader evaluation, reserve whole works,
including all editions and derived chord-only versions, and add
composers and orchestrators absent from training. Use both MIDI
metrics and blind listening with the same instrument patches.
Check source and redistribution rights before using more score
editions for a distributed model. Screen orchestral MusicXML from
PDMX as a possible source for generating additional reduction and
chord-only inputs. [PDMX](https://github.com/pnlong/PDMX)

The [primary planner evaluation](benchmark/MOOD.md) compares the requested
mood with unrelated scores tagged for similar instrumentation, register
and voicing. The original-score comparisons are secondary diagnostics.

The [trained offline planner](benchmark/PLANNER.md) includes the rotation, expanded corpus, held-out results and local MIDI generation commands.

See the [planned runtime integration](../ARCHITECTURE.md#model-based-orchestration-planner).

## Adaptive orchestration in 0.3.5

[Seven additional movements](benchmark/README.md) test the transfer of
the original section-writing modes and the new Adaptive option. Three
movements were scored after freezing the arranger. Their lower scores
show how far the close fit on the Promenades transfers to new material.
