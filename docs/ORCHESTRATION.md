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
