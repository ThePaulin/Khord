# MIDI preview verification

## Milestone 1 · Playback and routing

On Apple Silicon macOS, CMake 3.31.10, AppleClang 17 and the pinned JUCE
checkout built the Debug VST3. All seven CTest suites passed. The processor
test sends notes across a tempo and meter change, checks sample offsets and
bar-and-beat position, and checks shared-channel overlap, separate channels,
pause and resume, replacement, completion, Stop, Panic, incoming all-notes-off,
bypass, and host start, seek and stop.

Khord prepares preview tempo maps and MIDI events on the message thread.
Playback uses the source tempo map on the processor's sample clock, including
while the host is stopped if it continues to process the plug-in. Host
transport changes end the preview. Pause releases sounding notes and resumes
any notes still held at the paused position. Routing changes take effect on
the next audition. Shared channel and separate layer or part channels are
independent of file export. Live and preview notes that share a MIDI address
keep the address held until both have released it. A preview that exceeds the
available VST3 event capacity stops and releases its remaining voices as slots
become available.

### Manual DAW verification · Pending

1. Load Khord and a destination instrument with monitoring enabled. Route
   Khord's VST3 MIDI output to the destination. Import a MIDI file with a
   tempo change and a meter change. Audition a Palette card and then the
   full score in Shared Preview. Change the shared channel and confirm the
   destination receives every preview note on that channel.
2. Switch to Per-Voice Routing. Assign distinct channels to Palette melody
   and harmony and to two orchestral parts. Route the channels to separate
   instruments or patches in a multitimbral instrument. Verify each assignment
   by recording the incoming notes or observing a MIDI monitor.
3. Solo a score part and verify that only it sounds while all lanes remain
   visible and display the same position. Play the full score and select
   another part to check that it keeps playing. Compare the score lanes,
   editor and Palette card positions with the recorded onset and release
   times on both sides of the tempo change.
4. Pause during a held note and confirm that it releases, the bar and beat
   hold, and resuming plays the remainder. Repeat for Stop, Panic, switching
   previews, bypass, and host stop and seek. Check the recording or MIDI
   monitor for paired notes.

No DAW validation was performed for this milestone. Cubase compatibility
for preview and routing remains pending.

## Milestone 2 · Note editing and MIDI export

The same JUCE editor supplies the piano roll, velocity lane and editable note
list for both pages. Processor tests use the page controls and simulate roll
gestures to check selection, pitch and time movement, resizing, velocity,
add, delete, undo, redo and reset. They audition edited Palette layers on
separate channels, compare the outgoing sample offsets with the edited notes
and tempo map, and read the actual temporary file produced by the Drag MIDI
control. That file matches the Save writer byte for byte. The Orchestration
test edits two parts, verifies both in full-score playback and full-score
export, and checks that opening another part leaves playback running. It
then solos one track without moving the score back to the beginning. Export
and Drag MIDI serialize the same edited score with the same writer.

Palette notes and routing survive closing the editor, reopening a saved
project and starting a fresh instance with the last local workspace. Version 1
Palette state loads with generated notes and default preview routing. An
intentionally empty edited layer survives state round trip. Orchestration
retains the edited score, selection and routing when reopening the same
plug-in instance. A new instance from saved project state starts with an
empty Orchestration page, consistent with its existing session recall.
Tests cover both recall paths and generation changes on each page.

The note editor, full-score lanes and Palette cards were checked using
captures from the macOS JUCE interface. Native DAW drag reception, a real
instrument routing test, and Windows display scaling remain manual checks.
