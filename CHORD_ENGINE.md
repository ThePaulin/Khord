# Musical behavior
Represent pitches as MIDI integers 0–127, pitch classes 0–11; avoid ambiguous octave labels by displaying note number in mapping editor. Proposed default: MIDI 60 = C4. Chord formulas: major 0,4,7; minor 0,3,7; dim 0,3,6; aug 0,4,8; sus2 0,2,7; sus4 0,5,7; maj7 0,4,7,11; min7 0,3,7,10; dominant7 0,4,7,10; half-dim 0,3,6,10. Explicitly define remaining extension formulas and omissions in tests. Diatonic mode stacks scale degrees; Free/Guided use selected quality. Proposed default for out-of-scale input in Diatonic: ignore and indicate visually, not silently remap. Allow explicit quality override by switching to Guided.

Proposed first implementation: last-trigger priority, one active chord; track held triggers and exact emitted notes. Release current trigger restores previous held trigger if any, otherwise stops unless sustain latch enabled. New trigger replaces latched chord. Panic clears all owned notes, scheduled events and held state. Consume keyswitches; reject duplicate mappings and warn about overlap. Momentary switch restores previous effective value on release, including overlapping switches; latch persists until changed. Parameter changes affect next trigger by default; live revoicing is a later option. Inversions rotate chord tones upward; spread moves selected voices by octaves. Voice leading minimizes total pitch movement with deterministic tie breaks and respects explicit inversion/bass constraints. Never emit out-of-range notes; octave-fit or report impossible voicing. Auto bass adds root in configurable lower register, deduplicate shared pitches.

Strum/arp schedule sample-offset MIDI events across blocks; cancel stale pending events on release/retrigger/panic. Humanization bounded and seedable for tests. Suggestions rank in-key and borrowed candidates using harmonic function and voice-leading distance, no automatic playback. History stores chord identity, exact voicing, optional relative timing and velocity; bounded buffer. Replay through same note ownership path. These detailed defaults are proposals, not user-approved exact Orchid behavior.

## Octatonic scales

Both forms alternate semitones and whole tones from the selected tonic.

| Scale | Semitone offsets from the tonic |
| --- | --- |
| Octatonic (half-whole) | 0, 1, 3, 4, 6, 7, 9, 10 |
| Octatonic (whole-half) | 0, 2, 3, 5, 6, 8, 9, 11 |

Guided mode indicates the eight scale pitches. Diatonic mode stacks
alternate scale degrees. For either form, the resulting triads are
diminished and the sevenths are fully diminished. Extended chords can
repeat pitch classes in higher octaves as the stack wraps. Progression
endings follow the existing numbered scale degrees. Chord plans can also
use all eight degrees. Existing presets retain their scale selections.

## Mood suggestions

Set **Mood** in the **Suggestions** row. **Mood off** uses the standard
suggestion ranking. **Calm** favors settled chords and close movement.
**Bright** favors open-sounding tonic, dominant and major-colored degrees.
Both use chord tones from the selected scale. **Melancholy** favors the minor
side of the scale and can offer a borrowed triad from the parallel Major or
Natural minor scale. **Tense** favors chords with more pull and can offer a
secondary dominant leading toward the home scale's fifth, or a parallel
borrowed triad.

| Film-scoring mood | Suggestion behavior |
| --- | --- |
| **Wonder** | Favors a bright tonic and a major second-degree chord over the tonic bass, such as Cmaj7 → D/C. The D major chord is a marked departure in C Major and in scale in C Lydian. |
| **Suspense** | Holds the tonic in the bass under shifting chords, such as Am → F/A → B♭/A. Favors unsettled degrees and can alternate chromatic choices while **Home** is available. |
| **Heroic** | Favors strong tonic and dominant arrivals. In a minor scale it emphasizes ♭VI → ♭VII and can offer a major tonic after ♭VII or V, as in Cm → A♭ → B♭ → C. |
| **Bittersweet** | Favors the fourth degree. After it plays, offers its parallel color when chromatic, such as C → F → Fm → C. |
| **Intimate** | Favors shared notes, close movement, and in-scale sevenths. In Free and Guided modes the tonic suggestion has an added ninth, such as Cadd9 alongside Am7 and Fmaj7. |
| **Uncanny** | Offers a triad whose pitches lie a semitone from the tonic triad's pitches in major and minor, such as C → A♭m or Cm → E. |

The four suggestions include at most one chromatic choice, marked `*`. After
you play it, **Home** appears first and plays the tonic chord from the selected
scale. The remaining choices are in scale, with the fifth prioritized after a
secondary dominant. Suspense can also offer one new marked choice so you can
keep the tension going. The selected key, scale, and harmony mode stay in
place throughout. Playing an in-scale suggestion ends the departure. Every
suggestion plays only when you hold its button.

In Diatonic mode, in-scale mood suggestions use the selected chord depth.
In Free and Guided modes the mood sets their chord depth. A slash label shows
the tonic bass on applicable Wonder and Suspense choices. The pedal uses
**Bass register** in Settings and replaces the automatic root bass for that
chord. Presets and project state store Mood. Files saved before Mood
was introduced open with **Mood off**. Free Play disables suggestions.

## Progression suggestions

Turn on **Progression** and choose an ending and a length from one to ten
chords. Khord favors the tonic at the start when the cadence leaves room,
uses the usual mood and voice-leading rankings between the opening and
ending, and guides the last slots toward the selected ending.

| Ending | Suggested closing degrees |
| --- | --- |
| Open | Unrestricted |
| Authentic | Fifth → tonic |
| Plagal | Fourth → tonic |
| Half | Any other degree → fifth |
| Deceptive | Fifth → sixth |

Khord adapts these patterns to the selected scale, including modal scales.
For example, Natural minor uses its diatonic minor fifth, while Harmonic
minor supplies a major dominant. Authentic applies to the harmonic pattern
and keeps the selected inversion and other voicing settings. A one-chord
cycle offers the cadence's destination chord. Any manually played chord can
advance the progression, so the ending still depends on what you play.
[Open Music Theory on phrase endings](https://viva.pressbooks.pub/openmusictheory/chapter/intro-to-harmony/) ·
[University of Puget Sound on cadence types](https://musictheory.pugetsound.edu/mt21c/cadences.html)

Every successful new hardware, editor keyboard, or suggestion trigger
advances the count. Releases, returning to a previously held chord, rejected
triggers, and history playback leave the count alone. **Reset count** restarts
the cycle while a sounding chord can continue. Playing the final chord also
restarts the cycle. Changing length, toggling Progression, entering or
leaving Free Play, and recalling a preset or project start at zero.
Presets and projects store the options. Older files open with Progression off.

## MIDI Learn

Settings can be assigned to a MIDI note or Control Change on a specific MIDI
channel. A note press toggles a switch, advances a menu or value with
wraparound, or fires **Reset count**. A CC maps values 0–127 to the control's
range. Toggles switch at 64 and reset fires as a CC crosses from below 64 to
64 or above. Changes apply in incoming event order. Keyboard layout, play
style, and Divisi changes take effect on the next processing block.

Assignments intercept their channel and number before playable notes,
keyswitches, MIDI passthrough, and the MIDI input channel filter. Confirming a
conflict with another learned setting transfers the source to the new
setting. **Unset** restores ordinary routing for that source. CC120 and CC123
remain available for panic. Presets and projects include learned assignments.

## C5 Only and Free Play

New instances start in the last keyboard mode selected in the editor. Full
keyboard is the initial default. Projects and presets restore their saved
keyboard mode. C5 Only reserves MIDI 72–83 for live playing and consumes
keyswitches outside that range. Other notes are idle. Edit the active
keyboard's mappings in Settings. The two keyboard layouts save their mappings
separately in presets and project state.

| Default bank | MIDI notes | Assignment |
| --- | --- | --- |
| C2–A3 | 36–57 | All 22 chord qualities in menu order |
| C4–F♯4 | 60–66 | Root position, then first through sixth inversion |
| C5–B5 | 72–83 | Playable keys |

The default switches latch. Free and Guided harmony use the chosen quality.
Diatonic harmony continues to build its chords from the selected scale.
Octave −/+ shifts newly played notes or the entire generated voicing, including
auto bass. Held notes finish at their original output pitches. A chord beyond
the MIDI range is rejected. In Full keyboard the octave buttons scroll the
editor keyboard.

Free Play passes polyphonic note events with their original timing, velocity,
and physical input channels when Divisi is off. Editor notes use the selected
output channel when Divisi is off.
The selected keyboard layout still applies, including its C5 transpose and
reserved switches. In Full keyboard every allowed input note is playable.
Chord generation, history capture and replay, suggestions, and performance
effects are inactive in Free Play. The plug-in's input channel filter and
all-notes-off handling still apply.

## Divisi

Turn on **Divisi** in **Play controls** to split the final voicing by pitch.
For a chord containing C, D, and E from low to high, E goes to channel 1,
D to channel 2, and C to channel 3. Routing uses the pitches after inversion,
spread, voice leading, auto bass, and transpose, and applies in Free, Guided,
and Diatonic harmony. Strum and arp keep their playback order and timing.
Suggestions and history replay also use Divisi.

In Free Play, the held pitches determine the current ranks. Adding or
releasing a pitch can move a held note to another channel. Khord ends the old
note and restarts it on the new channel at the triggering sample. Multiple
sources holding the same pitch share one voice. If more than 16 distinct
pitches are held, the lowest pitches share channel 16.

Changing the toggle releases active notes and clears pending notes. The
toggle is saved in presets and projects. Older presets and projects open
with Divisi off.

## MIDI Control Change

Khord forwards unassigned CC numbers 0–127, including sustain (CC64), with
their values and sample offsets. With Divisi on, each forwarded CC is sent to all 16 channels,
including before any notes are played. At the VST3 event limit, note events
take priority and a CC is sent only if all 16 copies fit. With Divisi off,
CCs use the selected MIDI output channel in chord modes or their incoming
channel in Free Play. Set **MIDI input**
to **Omni** to receive controllers from every channel, or select a channel to
filter incoming notes and controllers. CC120 and CC123 still clear Khord's
held notes from any input channel and are then forwarded to the instrument.
CC64 operates the destination instrument's pedal independently of Khord's
chord sustain toggle.
