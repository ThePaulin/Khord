# Architecture
Proposed modules: pure C++ HarmonyEngine, VoicingEngine, KeyswitchState, NoteOwnership, PerformanceScheduler, SuggestionEngine, HistoryBuffer; JUCE processor adapter, editor, preset/state serializer. Separate pure engine tests from host wrapper. Use fixed-capacity event buffers and bounded queues; UI sends commands to processing thread, receives immutable snapshots; no locks, allocations, disk IO or UI calls on audio callback. Preserve sample offsets; handle note-on velocity zero, channel policy, transport discontinuity, panic and state changes. Default MIDI channel policy proposed: input omni, output configurable channel 1; no unhandled note passthrough unless explicitly enabled. Handle CC64 separately from internal latch; document chosen policy.

Critical gate: verify JUCE VST3 event input/output buses and Cubase routing. A pure MIDI-effect declaration may not be exposed as a usable insert in Cubase. Test an instrument-class VST3 wrapper with silent audio output and MIDI event output if needed; do not assume it works. Document actual routing to a second instrument track, recordability, and host version. If blocked, report alternatives before changing target. Keep engine independent of wrapper.

Use versioned state schema, validate imported presets, atomic file replacement, migration tests. Host state includes current parameters/mappings, not active notes; history persistence is not required for v1. Separate global preferences from per-preset settings; per-switch behavior is preset data. No external dependencies beyond justified pinned libraries. Build Windows x64 via CMake/MSVC; add CI if available. Verify licensing and redistribution conditions.

## Offline orchestration

The editor hands pitched notes and tick resolution to a pure C++ arranger.
It ranks simultaneous pitches into up to four source voices, carries sustained
notes through releases, and applies instrument ranges, octave targets, and
offbeat countermelody. The JUCE adapter reads and writes Standard MIDI Files.
It also converts the editor’s existing chord history snapshot to a sketch. The
plug-in instance owns the sketch, arrangement options and generated score
for its lifetime. Editors restore that in-memory state when reopened. File
I/O and arranging run on the editor thread and leave audio processing, live
MIDI routing, and the project and preset schemas untouched. Save and native
file drag use the same MIDI writer. Temporary drag files stay available for
the instance lifetime so a host can import them after the editor closes.

## Progression and MIDI Learn

The chord engine counts successful new live triggers and publishes the
progression position with its chord snapshot. The editor ranks cadence-aware
suggestions using the snapshot and current settings.

The processor classifies learned notes and CCs using fixed channel/address
tables. The editor accepts or declines captured sources before publishing
new assignments. Learned input enters the engine in event order. The engine
defers layout and routing changes that affect a whole block until the block
ends. Per-control atomic generations carry hardware values back to project
state and the editor, and fence out callbacks from before a control edit or
preset recall. Loading state restores settings and assignments with a fresh
progression count.

## Offline Melody Palette

The Palette uses the Orchestration MIDI parser and a pure C++ transformation
and harmonization engine. JUCE writes melody variants as type 0 MIDI and
harmonizations as type 1 MIDI with separate melody and harmony tracks.
Generation, previews, file export and native drop run on the editor thread.

The processor keeps an immutable snapshot of the original MIDI, a parsed
sketch, and the current options. The project JSON has an optional versioned
Palette entry containing the MIDI bytes and settings, separate from presets.
The last edited workspace is also replaced atomically in a local Palette
file. Loading a project takes precedence and leaves the local workspace
available for fresh instances. Both state paths are bounded. The audio
callback does not read or write Palette state.
