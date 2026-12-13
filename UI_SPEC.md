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
