# Khord

Khord is a MIDI chord generator in VST3 format. Play chords from a physical
MIDI keyboard or the editor, choose scale and voicing, and route the generated
notes to a separate instrument. Khord itself produces silent audio.

The harmony engine, performance editor, strum and arpeggiation, chord history,
suggestions, and preset library are implemented. The project owner verified MIDI
routing in Windows Cubase. Generated-MIDI recording and project restoration
still need host verification.

Choose **Keyboard → C5 Only** to play C5–B5 (MIDI 72–83). Quality switches start
at C2 and inversion switches start at C4. **Octave −/+** transposes the output
of the playable keys. Choose **Play style → Free Play** to play single notes or
chords directly. See [keyboard and play style details](CHORD_ENGINE.md#c5-only-and-free-play).

Turn on **Divisi** in **Play controls** to send the highest output pitch to
MIDI channel 1, the next pitch to channel 2, and so on. MIDI CCs such as mod
wheel, expression, and sustain reach all 16 channels with Divisi on.
See [Divisi](CHORD_ENGINE.md#divisi) and [controller routing](CHORD_ENGINE.md#midi-control-change).

Open **Suggestions** and choose a **Mood** to shape the next four chord choices.
**Wonder**, **Suspense**, **Heroic**, **Bittersweet**, **Intimate**, and **Uncanny**
join **Calm**, **Bright**, **Melancholy**, and **Tense**. After playing a
marked chromatic suggestion, choose **Home** to return to the tonic.
[Mood behavior](CHORD_ENGINE.md#mood-suggestions)

Turn on **Progression** above the suggested chords. Choose an ending and a
length of up to ten chords. Each newly played chord advances the count.
**Reset count** starts over, and Khord also starts over automatically after
the last chord. Right-click a performance control and choose **Learn** to
assign a MIDI note or CC, or **Unset** to remove the assignment.
[Progressions and MIDI Learn](UI_SPEC.md#progression-and-midi-learn)

Open **Orchestration** and drop a `.mid` or `.midi` file onto the page,
browse for one, or use Khord’s chord history. Choose **Full**, **Thin**,
**Dark**, **Bright**, **Warm**, or **Airy** for different instrument
combinations and registers. Try **Chamber (close)** for compact strings,
**Expansive (open)** for a broad string and horn texture, or **Jazz** to
follow thirds and sevenths through chord changes.
[Compare the same progression in all three](docs/ORCHESTRATION.md).

For piano MIDI, choose **Adaptive** to follow bass patterns, register
and note lengths. Short calls can pass between strings, winds and brass.
[Hear the new arrangements and compare them with Ravel](docs/benchmark/DIALOGUE.md).
Choose **Symphonic** or **Lyric winds** to arrange whole
sections. A single section track can carry multiple simultaneous players.
Choose **Processional brass** or **Pastoral winds** for individual lines.
[Hear both Promenades from Pictures at an Exhibition](docs/examples/README.md).

For the learned planner, choose a mood under **Planner · Piano MIDI** or
**Planner · Block chords** in the same menu. Use Block chords for chord
history or chord-only MIDI. The planner runs locally while the editor
remains available. [Planner evaluation](docs/benchmark/MOOD.md)
Turn on **Individual players** for separate single-note instrument
parts, including multiple flutes or string divisi. The planner favors
comfortable registers and connected lines. [Individual player workflow](UI_SPEC.md#individual-players)

For film cues, choose **Octatonic (half-whole)** or **Octatonic (whole-half)**
under **Scale**. Use **Orchestration → Plan chords** to lay out chord
symbols, scale degrees and rests in beats. Add a bass pedal to sustain one
pitch through the cue. **Use as source** orchestrates the sketch with the
selected mood. **Save plan MIDI** exports the chords and the sustained
pedal on separate tracks. [Chord plan controls](UI_SPEC.md#chord-planning)

Choose **Runs builder** to write a scale run with an exact note count,
starting note and ending note. Select **Up and down** to set the highest
note of the run. Use the run as an orchestration source or save it as MIDI.
[Runs builder controls](UI_SPEC.md#runs-builder)

Adjust the instrument on any part, toggle
doubling and countermelody, and select a part to edit its notes. Use **Play Score** or solo a part,
then save or drag a single part or the full edited score into your DAW. Reopening the same plug-in window keeps
the arrangement for the project session. In Performance, use **Replay all**,
**Pause**, and **Resume** to control chord history playback.
[Orchestration workflow](UI_SPEC.md#orchestration)

Open **Palette** and drop a MIDI melody or choose **Browse MIDI**. Khord
generates **Retrograde**, **Inversion**, **Augmented**, **Diminished**,
and four harmonizations in **Heroic**, **Sinister**, **Major**, and **Minor**.
Choose a card to edit its notes, select **Play** to audition it, or export it
with **Save** or **Drag MIDI**. The Palette restores its source, settings,
and edits from the saved project or your last local workspace.
[Melody Palette workflow](UI_SPEC.md#melody-palette)

Both pages preview through the DAW's MIDI routing. Play doubles as Pause and
Resume. Click or drag the amber playhead in the piano roll to cue playback.
Use **Shared Preview** for one destination or choose a MIDI channel beside a
Palette clip, harmonization layer or Orchestration part.
Drag a selection box or Shift-click notes to edit several together.
Use the mouse wheel over the piano roll to zoom around the pointer.
[Preview and editing controls](UI_SPEC.md#midi-previews-and-note-editing)

- [Milestone status and evidence](docs/IMPLEMENTATION_PLAN.md)
- [Build instructions and dependency pins](docs/BUILDING.md)
- [Release candidates](release/README.md)
- [Installation instructions](docs/INSTALLING.md)
- [Windows Cubase verification protocol](docs/CUBASE_ROUTING_TEST.md)

Run the independent engine tests with CMake 3.31.10 and Ninja.

```sh
cmake --preset engine
cmake --build --preset engine
ctest --preset engine
```

Khord is licensed under the [GNU Affero General Public License, version 3](LICENSE).
