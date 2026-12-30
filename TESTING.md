# Acceptance tests
- C4 major emits 60,64,67; minor 60,63,67; first inversion 64,67,72 with spread/voice leading disabled. C major diatonic D gives D minor; Guided permits chromatic roots.
- Keyswitch latch persists after release; momentary restores prior value; overlapping momentary switches and repeated notes do not corrupt state. No keyswitch note leaks. Sustain off releases; on holds until replacement/panic; auto bass toggles independently.
- Every emitted note-on has matching note-off under repeated triggers, shared pitches, overlapping input, preset recall, transport stop, UI focus loss and panic. Test MIDI boundaries, velocity zero, variable block sizes, scheduler cancellation and event ordering. Stress bounded queues and real-time safety.
- History timing on/off, replay, capacity; suggestions do not emit until clicked. Preset round trip, invalid file rejection, migration and host state restoration. No active notes restored.
- Pause history during a sounding chord and again between chords. Confirm
  immediate note-offs, silence while paused, and the remaining chord duration
  or gap after resuming. Check that normal completion, Clear and Panic return
  the button to Replay all.
- Change Mood in the Suggestions row and verify the choices change without emitting MIDI. Check every scale and harmony mode for in-scale chord tones in Calm and Bright. In Melancholy and Tense audition a marked chord, release it, then select Home and verify the original tonic and scale. Confirm matching note-offs, preset and project persistence, and Mood off for older presets.
- Audition Wonder in C Major and C Lydian and check the D/C label, tonic bass, and chromatic marker. In Suspense, play a marked chord and verify that the next choices include Home and a different marked chord over the same bass. Check Heroic's minor-to-major tonic, Bittersweet's same-root subdominant change, Intimate's diatonic added ninth, and Uncanny's chromatic mediant. Check recall of each new Mood value.
- UI mouse and physical MIDI parity, active/inactive feedback, resize minimum, 100/150/200% DPI, keyboard navigation, no clipping.
- In C5 Only, C2–A3 selects all chord qualities and C4–F♯4 selects inversions without emitting notes. C5–B5 plays and unassigned notes are ignored. Octave buttons shift new output while held notes release at their original pitches. Presets retain the layout, mapping banks, and transpose setting.
- At 840 × 680 in C5 Only, open all performance sections and check that switch labels and history fit. Collapse sections independently and check that the label text grows and stays readable without overlap. Scroll to a custom mapping at MIDI 127 and verify its full label fits. Check that a latched quality stays highlighted while a momentary inversion is held.
- Change the performance section layout, then close and reopen the editor and create a new instance. Check that both restore the saved layout and existing UI preferences. Start with a preferences file from before layout saving and verify that the original section defaults apply.
- Resize the editor and select C5 Only. Confirm the size and mode when reopening the same editor and when starting a fresh instance. Restore a project or preset saved in Full keyboard and confirm that it uses its stored mode and preserves the startup preference for new instances.
- In Free Play, overlapping notes on different channels keep their pitches, velocities and sample offsets. Test editor and physical note ownership, a style change with notes held, reloading state, and an all-channel panic at the VST3 event limit.
- Verify all 128 MIDI CC numbers, values and offsets, including ordered NRPN messages, sustain and all-notes-off. Test input filtering, output channel routing in chord modes and incoming channels in Free Play. At the VST3 output limit, confirm note events keep their slots and CC events outside the available slots are dropped.
- Enable Divisi and verify that the final voicing is ranked by pitch across all harmony modes, block, strum, arp, suggestions, and history replay. In Free Play, test same-sample notes, changing ranks across sample offsets, overlapping sources, the 16-channel limit, and panic during a dense burst. Change the toggle with notes active and verify their original note-off channels. Verify CC fan-out on all 16 channels, including with no notes held and at the VST3 output limit. Check preset and project persistence and Divisi off for older state.

## Cubase host testing

The project owner runs the [manual Cubase protocol](docs/CUBASE_ROUTING_TEST.md)
once the updated Windows installer is available on GitHub. Codex and CI run
the automated suites and installer checks and deliver the installer before
the manual Cubase run. Record the tested build, Cubase version, and results
when the project owner supplies them.

## Orchestration acceptance

- The processor suite checks the middle dots in both Planner headings
  and the Piano and Chords mood labels. The updated code passed all seven
  CTest suites in a local macOS Release build.
- Drop a type 0 and a type 1 MIDI file on **Orchestration**. Verify pitched
  notes are arranged with the expected rhythm, percussion on channel 10 is
  ignored, and the existing score stays available after a malformed file.
- Compare Full, Thin and Dark on a four-part sketch with independent note
  endings. Check the expected instruments, distinct inner parts, octave and
  unison doubling, and the offbeat countermelody. Disable each option and
  check that only the affected parts disappear. Try a monophonic phrase.
- Use captured chord history as the source. Reassign an instrument, export its
  part, and export the full score. Verify note-on and note-off timing, tracks,
  channels, GM program numbers and the original tempo and meter events.
- In a DAW, open the page at minimum size, drop a file from the OS file manager,
  browse for another MIDI file, and save both kinds of export. Import both
  into the DAW and check the resulting tracks and tempo map. Drag **Drag MIDI**
  next to a part export and next to **Export full score** onto a MIDI track
  and compare the results with the saved versions.
- With a score generated, change the mood, the toggles and a part instrument.
  Close and reopen the same instance and verify the page, source, score and
  choices are restored. A second instance should open with an empty score.

## Progression and MIDI Learn acceptance

- Open Suggestions at minimum editor size. Toggle Progression and verify that
  Ending, Chords and Reset count appear above the chord buttons. Play through
  each ending. Exercise a one-chord cycle, two- and four-chord phrases, and the
  ten-chord maximum. Verify automatic wrap and manual reset mid-phrase.
- Compare progression choices in major, minor and modal scales, with Mood on
  and off. Verify the selected voicing stays in effect. Try a held chord,
  rejected note, keyswitch, history replay and Free Play. Only new playable
  chord triggers should advance the count.
- Right-click a menu, slider, toggle and Reset count. Learn hardware notes
  and CCs. Exercise Cancel, Proceed and Unset against active keyswitches,
  playable notes, forwarded controllers and an existing assignment. Check
  channel-specific ownership, same-block ordering, pedal edge triggering,
  original note-offs for already-held keys, and panic-controller delivery.
- Save and recall a preset and a project. Verify progression settings,
  learned assignments, and hardware-adjusted settings survive, and counting
  restarts. Check that older presets migrate and invalid assignments are rejected.

## Melody Palette acceptance

- At 840 × 680, open **Palette**, drop or browse for a MIDI melody, and
  verify that all eight cards offer Save and Drag MIDI. Drop an invalid
  file and verify that the original stays available.
- Use a phrase with a pickup, uneven note lengths, and a rest. Verify
  backward event timing, inverted semitone intervals, and 2× and ½×
  onset spacing and note lengths. Include a pitch-range edge case
  and odd tick positions.
- Change the tonic, chord changes, and inversion pivot. Export each version
  and check the note-on/off timing, MIDI channels, track names, and
  tempo/meter. The four harmonizations should preserve the same melody on
  one track and put the generated notes on a separate track.
- Delete or move the original test MIDI. Reopen the editor, reopen a saved
  project, and create a fresh instance. Verify recall of the melody,
  settings, and page. Check legacy state and that Clear persists.
- In a DAW, drop a file from the OS file manager. Drag a transformed melody
  and a harmonization onto DAW tracks and compare them with saved copies.
  Verify that each DAW exposes both parts of the multitrack harmony file.

## MIDI preview and editing

The processor suite auditions both pages through their Play controls.
It checks sample offsets across tempo changes, shared and per-voice routing,
pause and resume, score solo, editor selection during playback, and note
cleanup on stop, replacement, panic and host transport changes. It also
checks edited playback against file events, including the Palette drag
payload, and tests state recall and regeneration. The piano roll gestures
cover selecting, moving and resizing notes and adjusting velocity. Preview
controls are tested by dragging the ruler while paused and while playing a
solo, then verifying MIDI cleanup and note chase. Card-level routing is
checked against MIDI output and project and workspace recall. See
[MIDI preview verification](docs/MIDI_PREVIEW_RESULTS.md) for results and
the manual DAW procedure.

## Film-scoring controls

All seven suites passed in a local Apple Silicon Release build with the
pinned JUCE revision. The processor suite applies a plan through the
Orchestration panel, reopens the draft, and checks the exported chord and
pedal events and timeline length. It also checks octatonic project recall
and the group editor's undo and zoom. Cubase results are pending the owner
run.

- Select both octatonic forms and compare membership and stacked chord
  tones, including extended chords that wrap the scale. Save and restore
  the selection. The existing mood suite exercises every available scale.
- In Orchestration, open Plan chords. Apply a mix of symbols, scale degrees,
  fractional lengths and rests. Enable a pedal and verify that its raw
  export is a single note on a dedicated track through the end of the cue.
  Check that malformed input leaves the current score available.
- In either piano roll, select a group with a box, move it in pitch and
  time, change its length or velocity, delete it, and undo. Check that
  other notes stay in place and wheel zoom keeps the cursor's tick in
  view. Try an overlapping move in an Individual players lane and check
  that the whole edit is rejected.

## Runs builder acceptance

- Build ascending and descending runs and an up-and-down run with a mid
  note. Check exact endpoints, note counts and turn pitch. The harmony
  suite checks skipped degrees, octatonic membership, one-note runs and
  impossible counts or directions.
- Open Runs builder, choose a new key and mode, set triplet timing and
  apply the run as a source. The processor suite checks the generated score,
  note-on and note-off events in the raw MIDI, and settings on reopening.
  An invalid turning note disables generation and leaves the score available.

## Piano reduction and voicing acceptance

- Compare the [three chord arrangements](docs/ORCHESTRATION.md) on the
  same material. Check that horns and reeds can hold a common tone across
  a ii–V–I and that open strings spread farther than close strings.
- Follow the [two Promenade comparisons](docs/ORCHESTRATION.md#piano-reductions).
  Check solo entries, handoffs and the wind chord over moving bass.
  Compare the piano note coverage separately from the orchestration cues.
- Change the channel and edit a flute line in Pastoral winds. Check that
  the matching reed line retains its channel and notes. Verify that toggling
  the optional parts does not move edits between the principal and alternate
  instruments and that export skips percussion channel 10.

## Section scores

- The engine suite covers held pedals, staggered hands, transposed register
  changes, repeated keys, brass and reed entry, doubling, velocity contrast,
  range and articulation. The processor suite checks distinct edit slots,
  MIDI track counts, percussion exclusion and switching back to edited lines.
- Compare the [four Promenade scores](docs/ORCHESTRATION.md#comparison-with-ravels-instrumentation)
  against the documented reference files. Check missed and extra instrument
  attacks separately. The independent reference data is optional and local.

## Individual players

- The orchestration engine suite checks overlapping piano notes, flute
  players, violin divisi, sounding ranges, exact piano timing, and capacity
  reporting. It checks both planner input types at two tick resolutions.
- The processor suite checks that both planner inputs expose the toggle and
  that exports name two flute players and three trumpet players on independent
  MIDI tracks and channels.
- The macOS universal Release build passed all seven CTest suites.

## Adaptive orchestration

The engine suite checks moving and repeated basses, transposition, register,
long chords and low runs. The processor suite covers Adaptive edit selection,
routing slots and MIDI export. The [seven-movement comparison](docs/benchmark/README.md)
runs separately using local, user-supplied reference files. Keep its three
held-out movements separate from development results. If future changes
use those pieces for tuning, select new evaluation pieces.

In 0.3.6 Ballet and Limoges became development examples. See the
[four fresh evaluations](docs/benchmark/DIALOGUE.md). The orchestration
suite checks pickup and echo colours, optional layers, sustained voices
and lead changes across rests at three timebases and two transpositions.
