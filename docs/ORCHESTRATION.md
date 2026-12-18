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
