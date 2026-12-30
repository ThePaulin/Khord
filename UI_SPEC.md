# UI specification
See references/ui-concept.png and the three cropped views. These are illustrative mockups, not pixel-perfect requirements or usable component assets. Working title and palette are provisional. Warm ivory #E6D9BD, charcoal #292A2B, amber #FFB340, teal #49C5B1, orange #E77735; keyswitch violet, trigger teal, generated notes blue. Use text/shape indicators as well as color. Tactile buttons, restrained hardware detailing, legible typography; no copied logos.

Main: header with preset name, settings, preset manager, panic; harmony and chord quality sections around central chord/note readout; voicing and performance controls; bass and sustain toggles; optional four clickable suggestions; collapsible history; keyboard at bottom. Mouse down/up mirrors MIDI note lifecycle; release on focus loss. Highlight assigned switches, active switches, input trigger and output notes distinctly, including overlapping roles. Keyboard range scrollable, mapping labels visible. Controls have tooltips and accessible names.

In History, **Replay all** becomes **Pause** during playback and **Resume**
while paused. Pausing releases sounding notes. Resuming sounds the rest of
the current chord or continues the remaining gap before the next one.

When Suggestions is open, each available chord colors its exact root key
green at 0%, 10%, 20%, or 30% transparency in suggestion order. Key markers
stay visible over the fill, and the key description gives the suggestion's
rank. The highlights clear when Suggestions is collapsed or disabled, or
when Free Play is selected.

The Suggestions row contains a Mood menu and up to four hold-to-play chord
buttons. An asterisk marks a chromatic mood choice, and a slash followed by a
note identifies a tonic pedal below a different chord root. After playing a
marked chord, the first button offers **Home** with the tonic note. Suspense
can offer a different marked choice alongside **Home**. The Mood menu is
disabled in Free Play and follows the Suggestions row's visibility.

The performance toolbar independently toggles Harmony, Chord readout, Play
controls, Suggestions, History, and C5 Only keyswitch labels. The keyboard and
its mode selector stay available. The **Divisi** toggle is in Play controls and
is available in every play style. While Divisi is on, the MIDI output channel
selector in Settings is disabled. In C5 Only, the current mapping names sit below
the keyboard, connected by lines that scroll with their keys. Active switches
use a thicker neon lime line, a matching label and the `S*` key marker.
Collapsing other sections increases the label text size and the spacing
between staggered labels. The rail uses the freed space under the keyboard.
Khord saves each section's expanded or collapsed state and the editor size
as per-user preferences, then restores them when the editor opens. New
instances start with the last keyboard mode selected in the editor. Projects
and presets restore the keyboard mode they contain.

Settings: keyswitch table with function, MIDI note, learn, behavior; global default plus per-switch override. History enable/timing toggle and capacity. MIDI channel/routing settings; UI scale preferences. Presets: list, search, save/save as, rename, import/export, delete with confirmation. Preserve unsaved-change warning. Resizable layout, proposed default 1100x700 logical pixels; minimum determined by usability testing, reflow or scroll rather than clip. Support Windows DPI scaling and host resize negotiation. No audio controls. Written spec overrides any inconsistent mockup text.

## Progression and MIDI Learn

The **Progression** toggle sits above the Mood and suggestion buttons.
Turning it on reveals **Ending**, **Chords**, the played-chord count, and
**Reset count**. The length includes the first chord. The count returns to
zero automatically after completing that length. The controls follow
Suggestions visibility and are inactive in Free Play.

Right-click a learnable control and choose **Learn**, then play a key, move
a knob, or press a controller pedal. This works on the chord, voicing, play
style, progression, and mood controls, and on MIDI output and bass register
in Settings. The menu shows an existing assignment and offers **Unset**.
If the source is already in use, Khord describes the conflict and offers
**Cancel** or **Proceed**. The conflict prompt leaves the existing assignment
in place until you choose **Proceed**.

## Orchestration

Open **Orchestration** in the header. Drop one `.mid` or `.midi` file anywhere
on the page, select **Browse MIDI**, or select **Use chord history** after Khord
has captured chords. Chord history uses the same note lengths and spacing as
replay, converted to MIDI ticks at 120 BPM. Closing and reopening the same
plug-in window restores the source, score, mood, toggles and instrument
choices. If Orchestration was open when the window closed, it opens there
again. Export a MIDI file to keep a copy beyond the current project session.

The mood sets the ensemble, register, doubling, and countermelody spacing.
**Full** layers strings, winds and brass. **Thin** keeps one inner voice and
starts with doubling off. **Dark** uses lower registers and darker winds.
**Bright** pairs upper winds with trumpet. **Warm** uses oboe, strings
and a softer horn layer. **Airy** gives flute and lighter strings more space.

**Chamber (close)**, **Expansive (open)** and **Jazz** jointly voice the
principal parts. These modes can move notes by octaves and exchange the
inner lines. The low and high pitch classes stay on the outside at chord
attacks. Jazz treats the bass as the root when ranking guide tones.
[Voicing examples and limitations](docs/ORCHESTRATION.md)

The timeline aligns all parts to the source. Each row shows its role and has
an instrument picker, an **Export** button and a **Drag MIDI** control.
Doubling aims for unison or an
octave, with octave fitting for the instrument’s range. The countermelody uses
available inner chord tones and favors movement against the melody. It needs
overlapping harmony, so a monophonic sketch generates melody and any enabled
melody doubles. Arpeggiated and densely layered sketches are interpreted by
sounding pitch. A four-part sketch gives the clearest voice separation.

Individual parts and **Export full score** produce type 1 MIDI with named
tracks, General MIDI programs, and the input tempo, meter and key signature
events. Drag **Drag MIDI** beside the appropriate export onto a DAW track
that accepts MIDI file drops, or save and import the file to assign and
audition orchestral sounds.
Inputs accept type 0 and type 1 MIDI with ticks-per-quarter timing, up to
1 MiB and 20,000 pitched notes. MIDI channel 10 is treated as percussion.
The arrangement uses note timing and velocity. It omits the source’s
controller, pitch bend and program change messages.

### Chord planning

Choose **Plan chords** in Orchestration. Enter one chord symbol, scale
degree, or `rest` per line, followed by an optional length in quarter-note
beats. For example, `Cm 2`, `F#dim7 1.5`, and `rest 0.5` fill one bar.
Omit the length for four beats. Lengths from 0.25 to 32 beats and up to 64
entries are supported. Chord symbols include `m`, `dim`, `aug`, `sus2`,
`sus4`, `6`, `m6`, `maj7`, `m7`, `7`, `m7b5`, `dim7` and the
major, minor, or dominant ninth, eleventh and thirteenth suffixes.
A plain note name gives a major triad. Roots accept sharps and flats.
A degree alone uses a triad stacked from the Performance key and scale.

Set a tempo between 20 and 300 BPM and optionally choose a **Bass pedal**
from C1 to B2. The pedal begins at tick zero and sustains through every
chord and rest. **Use as source** arranges the sketch using the current
orchestration settings and starts a new score. The arranger can revoice
the pedal with the rest of the source. **Save plan MIDI** preserves the
pedal's exact pitch and duration as its own track alongside the chord
track, with the chosen tempo and a 4/4 meter. The draft stays available for
the life of the current plug-in instance.

### Runs builder

Open **Runs builder** in Orchestration. Choose the **Key**, musical
**Mode**, **Starting note**, **End note**, **Note count**, and **Direction**.
**Up** and **Down** move strictly in that direction. **Up and down**
includes the selected **Mid note** once as the highest pitch, then descends
to the chosen end note. The count includes the endpoints and mid note.
The builder shows the pitches in order and spreads skipped scale degrees
across each leg. It reports when a pitch is outside the scale or the
selected range cannot fit the requested count.

Choose eighth notes, sixteenth notes, sixteenth-note triplets, or
thirty-second notes. **Use run as source** replaces the source and arranges
the run with the current settings. **Save run MIDI** writes the exact
pitches as a single note track at 120 BPM. The builder starts with the
Performance key and scale and keeps its own settings for the life of the
plug-in instance.

### Piano reduction moods in Orchestration

**Processional brass** starts with doubling on. **Pastoral winds** starts
with it off. Piano modes share a separate Countermelody preference starting
off. Switching back restores the previous preference for chord moods.
An instrument change within a score creates a separate editable part.
See [piano reduction settings and examples](docs/ORCHESTRATION.md#piano-reductions).

**Symphonic**, **Lyric winds** and **Adaptive** use section tracks and start with doubling
enabled. A track may contain several simultaneous notes. Use polyphonic
instruments when previewing or importing these scores. Each section mood
keeps its own note edits and undo history while the editor is open. Switching
back to a single-line mood restores that score’s edit bank. Loading a new
source clears all four banks. Channel assignments follow routing slots.
General MIDI approximates bass clarinet with clarinet and contrabassoon with
bassoon. Use the named instruments in a DAW for the intended registers.

**Adaptive** follows the piano texture. A repeating pedal can bring in a
solo reed, moving low octaves can use bass clarinet and low strings, and
sustained writing can bring in brass. Alto sax is also available from the
instrument menu. In fast figures, leaps and repeated attacks can move the
lead between sections. Turning doubling off removes optional reinforcement
such as harp on high wind chords. [Listening examples](docs/benchmark/DIALOGUE.md)

### Individual players

Select a mood under **Planner · Piano MIDI** or **Planner · Block chords**
and turn on **Individual players**. Parts such as **Flute 1**, **Flute 2**,
or **Trumpet 1**, **Trumpet 2**, and **Trumpet 3** can sound together, with
one note at a time per part.
String lanes use **Divisi 1**, **Divisi 2**, and so on. Preview starts with
separate MIDI channels for the players. Full-score exports have a named
track and separate pitched channel for each player. Individual parts can
be edited, soloed, saved, or dragged into a DAW.

The chosen mood sets the instruments and the available players, up to four
per instrument. Each lane uses its instrument's sounding range, and the
editor rejects pitches outside that range and
notes that overlap within the lane. Piano MIDI retains source timing. The
planner uses the same instrument balance as the section planner when
choosing available players. It can octave-shift notes toward each instrument's
preferred register and favors nearby pitches between successive notes.
Up to 14 player lanes
are available, with a separate lane reserved for Countermelody. On a new
attack, bass and melody take precedence over inner notes when space runs
out. The status line reports notes omitted for lack of an available player.
Player edits and preview routing return when you switch back to the mode
within the same plug-in instance.

## Melody Palette

Open **Palette** in the header. Drop one `.mid` or `.midi` file anywhere on
the page or choose **Browse MIDI**. Each card shows a piano roll on a common
time scale. Teal shows the melody and violet shows added harmony. Drag a
card's **Drag MIDI** onto a DAW track that accepts MIDI files, or use **Save**
and import the file. **Clear** removes the source and its eight variations.

| Variation | Khord's MIDI treatment |
| --- | --- |
| Retrograde | Reflects each note's start and end within the span from the first onset to the last release. This reverses the rhythms, rests within the phrase, and note order of a monophonic melody. Any count-in before the phrase stays in place. |
| Inversion | Reflects pitches around the first note by default, preserving interval size in semitones and reversing direction. **Pitch range centre** reflects around the midpoint between the highest and lowest notes. A first-note inversion can shift by an octave to fit MIDI 0–127. For a range too wide for an octave shift, Khord uses the range centre. |
| Augmented | Doubles note lengths and onset spacing from the clip origin. |
| Diminished | Halves note lengths and onset spacing. Khord doubles MIDI tick resolution to represent half ticks when possible. For MIDI already above 16,383 ticks per quarter note, it rounds to the original tick resolution with a one-tick minimum duration. |
| Heroic | Favors tonic and dominant arrivals, the borrowed major ♭VII, and widely spaced voicings with low open fifths. |
| Sinister | Sets a low tonic pedal against minor and chromatic harmony, favoring diminished colors, the lowered second, and the tritone region. |
| Major | Harmonizes with diatonic major-key chords, emphasizing tonic, subdominant, and dominant. |
| Minor | Harmonizes with minor-key chords and includes the major dominant with the raised leading tone. |

Retrograde, inversion, augmentation, and diminution follow the standard
motivic techniques. Khord uses real (chromatic) inversion, which preserves
the sizes of intervals in semitones. [University of Puget Sound, Melodic Alteration](https://musictheory.pugetsound.edu/mt21c/MelodicAlteration.html)

In the four harmonizations, the source melody keeps its pitches, velocities
and timing on a separate MIDI track. Chord selection favors chord tones at
phrase accents and on longer notes, and considers tonic arrivals and
movement from the previous harmony. Heroic and Sinister are Khord's
film-scoring voicings. The borrowed ♭VII reflects Mixolydian color, while
the tonic pedal can clash against the chromatic chords above it.
[Open Music Theory, Harmony and Cadences](https://viva.pressbooks.pub/openmusictheorycopy/chapter/intro-to-harmony/) ·
[Tom Schneller, Modal Interchange in John Williams](https://www.researchgate.net/publication/273276987_Modal_Interchange_and_Semantic_Resonance_in_Themes_by_John_Williams) ·
[Music Theory Online, Bernard Herrmann's Harmonic Polytonality](https://www.mtosmt.org/issues/mto.25.31.4/mto.25.31.4.moreira.html)

**Harmony tonic** sets the tonal centre for all four harmonizations. Auto
uses the key signature at the first note or estimates the tonic from
the melody. Select a tonic explicitly for ambiguous or modal phrases.
**Chord changes** sets harmony slots one, two, or four quarter notes apart
from the phrase's first onset. New chords start with played notes.

The Palette accepts type 0 and 1 Standard MIDI Files with quarter-note
timing, up to 1 MiB and 20,000 pitched notes. It imports pitched notes from
all tracks, ignores percussion on MIDI channel 10, and combines overlapping
instances of the same pitch within an exported track. Tempo and meter stay
at their original beat positions. Exports carry notes and relevant tonal
metadata. Imported CC, program changes, and pitch bend are excluded.

The original MIDI bytes and the Palette settings are embedded in the host
project and also saved locally as the last edited workspace. Reopening the
editor, reopening the saved project, or starting a fresh instance recalls
the corresponding workspace, even if the original MIDI file moved. Project
state takes precedence over local recall. Older projects start with an
empty Palette.

## MIDI previews and note editing

Palette cards have **Play**, **Save**, **Drag MIDI**, and a MIDI channel
selector. Harmonizations have separate **Mel** and **Harm** selectors for
melody and harmony. Select a card title or preview area to edit its notes.
Orchestration has **Play Score** and a MIDI channel selector and **Solo**
beside each part. Select the part's role or score lane to edit it without
changing what plays. Soloing during score playback keeps the current
position. Choose the active **Solo** button again to hear the full score.

Each Play button becomes **Pause** for the active preview and **Resume**
while paused. Pausing releases the sounding notes. **Stop** returns the
preview to the beginning. The ruler shows bars and beats from the imported
meter. Click in the ruler or drag the amber playhead to set the preview
position. Playback continues from that point when you release a drag
started during playback. Seeking while idle or paused sets a silent cue
point for Resume. A host start, stop or seek ends the preview.

Both pages start with **Shared Preview** on channel 1. Choose a clip or
part's channel to switch to **Per-Voice Routing** and assign that destination
channel. Switch back to Shared Preview to use the shared channel for every
clip or part. Routing affects preview through the DAW. MIDI files retain
their export channels. Palette retains per-clip and layer settings in its
workspace and project. Orchestration retains each part's channel for the
plug-in instance. Routing and note changes take effect the next time you
play the preview.

Use the piano roll to select and move notes in time and pitch. Drag a box
from empty space to select several notes. Shift-click or Ctrl/Cmd-click
toggles a note in the selection. Hold one of those modifiers while drawing
a box to add to the selection. Ctrl/Cmd+A selects the lane, and Escape clears
the selection. Drag any selected note to move the group, a right edge to
resize it, or a velocity bar to change velocities. The group keeps its
relative values and stops at MIDI boundaries. An invalid edit to an
individual player rejects the whole group.

The fields above the roll show the focused pitch, start, length and
velocity. Changing a value applies that amount of change to the group.
Start and length are in MIDI ticks. Scroll over the roll to zoom in or out
in time around the pointer. Use the scrollbar to move through the zoomed
timeline. Double-click empty space or use **Add note** to insert a note.
**Delete** removes the selection. **Undo** and **Redo** apply each group
edit in one step within the open part or layer. **Reset** restores the
generated notes. Save and Drag MIDI include edited notes.

Changing generation options updates generated lanes and retains edited
lanes in sounding pitches. Orchestration matches edits by part role and
doubling order. Returning a part hidden by a generation setting brings
back its edits. Loading a different source starts a new set of edits.
Palette stores edits in the project and last local workspace. Orchestration
stores its score and edits for the current plug-in instance. Export the
full score for portable recall outside that instance.
