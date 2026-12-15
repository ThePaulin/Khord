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

### Manual DAW verification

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

Ardour 8.4 on Ubuntu 24.04 ARM64 loaded the packaged VST3 and routed its
output through JACK at 48 kHz to an ACE Reasonable Synth track. In Shared
Preview, the monitor received Palette and full-score notes on channel 1.
In Per-Voice Routing, the Heroic melody and harmony arrived on channels 1
and 2. The synth produced audio in both modes. Full-score notes arrived
on all eight displayed channels. Selecting a different editor row kept
the preview running. Switching to melody solo kept the timeline running
and restricted new notes to the melody channel. The score playheads and
the open editor advanced together through the fixture's tempo and meter
change. The final Palette capture showed onset spacing drop from about
76,800 to 57,600 samples at the tempo change. Every captured note had a
release after the host transport started.

Windows Cubase preview and routing still need host testing.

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
captures from the macOS JUCE interface and Ardour. In Ardour, a piano-roll
edit changed the first Heroic melody note from 72 to 77. The preview and
the MIDI dropped into the Ardour session both contained note 77. The
dragged file matched the file from Save byte for byte. Ardour also imported
the full orchestration score from the native Drag MIDI control.

Host testing found clipped Palette action and shared-channel captions and
a list row that could display a stale pitch after a roll gesture. On the
rebuilt package, those captions were legible and a roll edit changed the
displayed pitch from 77 to 81 immediately. The earlier edit and imported
region were present when the Ardour session reopened. One earlier run
encountered an X11 `BadWindow` error while closing the floating editor
after a score drop. The session was recovered. The later Palette drop
was saved and reopened successfully. Windows display scaling remains
unverified.

## 0.3.0 release build

The macOS universal Release build passed all seven CTest suites. The
processor suite also passed under both arm64 and x86_64 (Rosetta).
The expanded package's VST3 matches the Release bundle byte for byte,
provides arm64 and x86_64 slices, reports 0.3.0, and passes strict ad-hoc
signature verification. A macOS VST3 host harness ran both slices from
the expanded package. It opened the Palette editor, auditioned an edited
harmonization in Shared Preview and Per-Voice Routing, checked the accessible
bar and beat, observed Stop note-offs, and verified project state recall and
silent audio. The native package-install attempt used an isolated disk image
and stopped at macOS Installer's administrator requirement.

Both Ubuntu 22.04 Release builds passed all seven CTest suites. The Linux
packaging workflow installed each archive twice into an isolated destination
and compared the installed VST3 to the packaged module. The archives were
then inspected for the expected ELF architecture, 0.3.0 VST3 metadata,
executable installer and license files. The x86-64 run used the x86-64
environment in Docker Desktop on Apple Silicon.

The Windows x64 Setup was built from `13e968f`, which includes the shared
MIDI note editor and the Ardour UI fixes. All seven Release CTest suites
passed on Windows Server 2022, including the processor suite for both editor
pages. Setup installed to an isolated location. The installed x64 VST3,
0.3.0 module manifest, and license notices matched the build inputs. The
downloaded artifact matched the archive digest recorded by GitHub Actions.
[Windows CI job](https://github.com/ThePaulin/Khord/actions/runs/49627228544/job/152838251833)

The project owner runs Cubase host tests manually after the Windows installer
is available on GitHub. The SHA-256 manifest covers every installer in the
release folder.

## 0.3.1 piano roll and preview transport

All seven macOS Debug CTest suites passed. Processor tests select, move and
resize notes in the full-width roll and edit velocity. The Palette test
pauses from its card, drags the playhead across a tempo change and resumes a
held melody and harmony pair on their assigned channels. The Orchestration
test seeks while a solo is playing, checks note-off and reattack, then uses
the score's Play/Pause toggle to release and resume the solo. Palette
retains different channels for different clips and layers in both project
and workspace state. The edited Save and Drag MIDI files keep the export
channels and remain byte-identical.

Native editor captures on macOS were inspected for the ruler, velocity
lane, one- and two-digit clip channel numbers, and action labels. The
Palette card controls were checked at 840 × 680.

The 0.3.1 installers use source commit `5808e1d`. The Windows x64 and
two Ubuntu 22.04 Release jobs passed all seven suites. Windows Setup
installed to an isolated location and matched the built module, manifest
and license notices. Each Linux install matched the package. Downloaded
artifact ZIPs matched the GitHub Actions SHA-256 digests. The Linux archives
also passed architecture, metadata and license inspection.
[Windows and Linux build jobs](https://github.com/ThePaulin/Khord/actions/runs/49641133027)

The macOS 12+ package was built locally from the same commit. The universal
Release build passed all seven CTest suites, and the processor suite also
passed under Rosetta. The expanded installer module matched the locally
built binary, reported version 0.3.1 and passed strict ad-hoc signature
verification. The packaged VST3 passed the host harness under arm64 and
x86_64 in local execution, including preview routing, position, note-offs,
project recall and silent audio. The first Intel harness invocation in the
installer download session missed the expected note-ons. The same payload
passed in subsequent local runs. Cubase results will be supplied by the
project owner.
