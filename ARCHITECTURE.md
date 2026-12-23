# Architecture
Proposed modules: pure C++ HarmonyEngine, VoicingEngine, KeyswitchState, NoteOwnership, PerformanceScheduler, SuggestionEngine, HistoryBuffer; JUCE processor adapter, editor, preset/state serializer. Separate pure engine tests from host wrapper. Use fixed-capacity event buffers and bounded queues; UI sends commands to processing thread, receives immutable snapshots; no locks, allocations, disk IO or UI calls on audio callback. Preserve sample offsets; handle note-on velocity zero, channel policy, transport discontinuity, panic and state changes. Default MIDI channel policy proposed: input omni, output configurable channel 1; no unhandled note passthrough unless explicitly enabled. Handle CC64 separately from internal latch; document chosen policy.

Critical gate: verify JUCE VST3 event input/output buses and Cubase routing. A pure MIDI-effect declaration may not be exposed as a usable insert in Cubase. Test an instrument-class VST3 wrapper with silent audio output and MIDI event output if needed; do not assume it works. Document actual routing to a second instrument track, recordability, and host version. If blocked, report alternatives before changing target. Keep engine independent of wrapper.

Use versioned state schema, validate imported presets, atomic file replacement, migration tests. Host state includes current parameters/mappings, not active notes; history persistence is not required for v1. Separate global preferences from per-preset settings; per-switch behavior is preset data. No external dependencies beyond justified pinned libraries. Build Windows x64 via CMake/MSVC; add CI if available. Verify licensing and redistribution conditions.

## Orchestration generation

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

## Melody Palette generation

The Palette uses the Orchestration MIDI parser and a pure C++ transformation
and harmonization engine. JUCE writes melody variants as type 0 MIDI and
harmonizations as type 1 MIDI with separate melody and harmony tracks.
Generation, preview preparation, file export and native drop run on the editor thread.

The processor keeps an immutable snapshot of the original MIDI, a parsed
sketch, and the current options. The project JSON has an optional versioned
Palette entry containing the MIDI bytes and settings, separate from presets.
The last edited workspace is also replaced atomically in a local Palette
file. Loading a project takes precedence and leaves the local workspace
available for fresh instances. Both state paths are bounded. The audio
callback does not read or write Palette state.

## Preview scheduling and editable lanes

Each page builds a preview plan on the message thread from the same note
lanes and conductor used for MIDI export. It resolves tempo and meter,
normalizes overlapping notes at each routed MIDI address, and prepares
ordered events and note intervals. A three-slot mailbox swaps plan storage
between the message and processing threads. The processing thread schedules
MIDI within blocks, publishes a lightweight position snapshot, and tracks
each preview address independently of the live engine. The adapter shares
the existing VST3 event budget and protects live note output. Owned preview
notes are released on cancellation, and resuming or seeking a preview chases notes active at the new position.
The ruler shares the scheduler's meter map. The message thread publishes the
target MIDI tick with a preview plan. The processing thread maps it to seconds,
seeks the ordered events and chases notes using fixed-capacity voice state.

The note editor works with sounding-pitch overrides for each generated lane.
Palette persists its layer overrides and preview routing in workspace schema
version 2. Per-clip channel overrides are optional and older workspaces use
their saved melody and harmony channels as defaults. A missing override uses generated notes and an empty override
represents a deliberately silent layer. Orchestration keeps overrides
and routing in the instance session, keyed by voice role and doubling order.
Save and external file drag use the same serializers. Imported source
material remains available to regenerate and reset the working lanes.

## Offline orchestral voicing and handoffs

The new chamber, expansive, jazz and piano palettes score octave placements
jointly at note boundaries. Each search visits up to two permutations of
the inner pair. Candidates are limited to playable pitches of each class
and must descend strictly through the four principal roles. The previous
assignment supplies the motion cost. This search runs on the editor thread.

In piano modes, an extra line carries the horn solo or second low voice.
Section changes split lines at note attacks before preview and export.
Each of the first four roles reserves its third routing slot for the
alternate section in these palettes. Slots 13 and 14 (zero-based) hold
the two featured instruments. The maximum score stays within the existing
15 pitched MIDI channels. No new state or processing runs on the audio thread.

## Polyphonic section scores

SectionWriting.cpp runs only for Symphonic and Lyric winds. A sorted piano
attack list feeds a sounding-pitch map. The grouping tolerance is one
sixteenth of a quarter note, bounded by releases and repeated keys.
Straight block progressions first use the existing joint octave search.
Section writing keeps one polyphonic track per desk with bounded simultaneous
notes and no overlapping copies of the same pitch within a track. The optional
answer uses the existing piano counter generator. The layout reserves slot
14 for this part. Routing, edit and export use the assigned slot independently
of which other tracks are silent. Each new mode has a separate session edit
bank to prevent a section override from replacing a single-line part.

## Model-based orchestration planner

The [mood planner](docs/benchmark/MOOD.md#use-in-khord) is selectable
on the Orchestration page for piano MIDI and block chords. It uses
embedded count tables and the eight evaluated palettes. The desk writer
applies playable ranges, section capacity and the selected optional layers
before passing the result to the existing note editor, preview and export.

The editor sends a copy of the source notes and options to a background
worker. Only the latest request can publish a score on the message thread.
A change of options keeps the current score available until a result is
ready. Loading a new source starts a new score. The audio callback handles
preview events through the existing MIDI path.

Individual players uses the same background predictions with a separate
assignment pass. Each mood reserves stable slots by instrument and player
number. The player and section writers share the desk score, which accounts
for the mood's instrument shares, learned preferences, register and other
notes in the same attack. The player writer also considers playable octave
placements and recent melodic motion. It reserves the complete sounding
interval on a player and balances Full mood reinforcements after placing
the principal notes. Player edits use separate
session banks. Preview routing starts in per-voice mode, and full-score
MIDI export maps the player slots to the pitched channels.
