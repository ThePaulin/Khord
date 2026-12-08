# Milestone 1 validation — 2026-12-08

Local scaffold, build and tests are implemented. The project owner verified MIDI
routing in Windows Cubase on December 8, 2026. Generated-MIDI recording remains
open. See the [routing evidence](CUBASE_ROUTING_TEST.md).

## Implemented scope

- C++17 engine library, CMake/CTest, pinned JUCE dependency, Windows x64 preset
  and an unexecuted Windows CI workflow.
- Instrument-class VST3 with MIDI event input/output, no audio input, silent
  stereo output, no synthesis, no custom editor and no runtime network service.
- Minimal major-triad probe: input omni/output channel 1, velocity preserved,
  sample offsets preserved, last-trigger priority and restoration of prior held
  triggers. These are isolated test policies, not final approval of the proposed
  defaults. Duplicate note-ons replace the same channel/note identity.
- Exact note ownership and release, velocity-zero note-off, octave-fitting above
  MIDI 120, CC120/123 panic, reset/state-recall flush, transport playing-to-stopped
  flush, bypass flush and deferred flush after a zero-sample callback.
- Version marker only for host state; active notes are never serialized/restored.
  All other MIDI, including CC64 and SysEx, is consumed. Musical sustain, mapping,
  quality selection and the complete preset schema are later milestones.
- Maximum 32 input events/block and 195 reserved output events. Overload drops
  that entire input block, releases owned notes and clears held state. It does
  not silently retain a held trigger whose release might have been dropped.

## Build and test evidence

Local: Apple Silicon/arm64, Xcode 26.3 build 17C529, Apple Clang 17.0.0
(clang-1700.6.4.2), CMake 3.31.10, Ninja 1.13.0, Debug, macOS deployment
target 12.0. Exact commands and the temporary tool paths are in BUILDING.md.

| Check | Result |
| --- | --- |
| Configure pinned JUCE and compile VST3 | Passed |
| VST3 manifest helper loads bundle and emits metadata | Passed; Instrument category, VST SDK 3.8.0 |
| Final ad-hoc bundle signature, `codesign --verify --deep --strict` | Passed |
| CTest engine + actual JUCE processor | **2/2 passed** |
| UBSan engine | **1/1 passed**, no reported undefined behavior |
| AddressSanitizer + UBSan | **Unverified**: startup hangs before main; timed out |
| CMake configure/build/test preset parsing | Passed on local platform; Windows generator not executed |
| Windows build and CI execution | Pending |
| Cubase MIDI routing | Verified by the project owner. Host version and exact route settings pending. |
| Cubase scan details and generated MIDI recording | Pending |

Engine assertions cover exact C4 major pitches/velocity/offset, note-on zero,
replacement ordering, overlapping channels, previous-held restoration, inactive
release, repeated triggers, every MIDI root 0–127, ignored CC64/unsupported input,
panic, overflow, all 2048 held channel/note identities, dense input and a seeded
50,000-event ownership stress. Every emitted note-on is balanced after panic.
The engine test forbids ordinary C++ `new`/`new[]` on its processing stress path;
fixed-capacity state contains no dynamic containers.

Processor assertions cover silent audio, bus/channel policy, preserved offsets,
block sizes 1/17/64/257/512 and zero, stop, CC panic, state recall, bypass, long
SysEx consumption and overload. A further 500 dense blocks exercise 16,000
triggers while asserting unchanged MIDI backing-storage address. The processor
test uses the pinned wrapper's 2048-byte reservation contract.

## Findings corrected during validation

The temporary Ninja was initially absent from PATH for JUCE's nested manifest
helper build. Adding its directory fixed that environment issue.

The pinned JUCE CMake path signs the macOS bundle before writing moduleinfo.json,
which invalidated strict resource-signature verification. The project now
ad-hoc signs and verifies the completed bundle after manifest generation.
This is local development signing, not distribution signing/notarization.

AddressSanitizer hangs during runtime initialization in this environment, both
for the instrumented engine and a separate minimal hello-world executable.
A 30-second bounded engine rerun also timed out outside the sandbox. UBSan-only
hello-world and the full engine suite both pass. No successful ASan run is claimed.

## Real-time review and remaining limits

Owned processing uses fixed arrays and bounded loops, raw MIDI metadata and a
lock-free atomic panic request. It does not allocate, lock, perform file/network
I/O or call UI code. It reserves no memory in processBlock. Maximum output is
1755 bytes, below the pinned JUCE VST3 wrapper's `ensureSize(2048)` in
`preparePlugin`. MIDI data is cleared/reused rather than swapping away capacity.
Direct processor clients must provide the same preallocated buffer contract.

This is not an end-to-end host real-time certification. JUCE's input conversion
and host code precede the owned callback and may grow their buffers on excessive
input/SysEx. Full host/wrapper allocation instrumentation and overload behavior
remain integration checks. Unit tests check ordinary C++ allocations in the
engine and MIDI backing storage in the adapter; they do not instrument every
system allocator or host operation.

Flushes can be delivered only if the host provides a processing callback. Actual
stop, disable, removal and project-close behavior require host testing. Arbitrary
transport seeks/loop discontinuities, UI focus lifecycle, scheduling, keyswitches,
sustain, bass, other chord qualities, presets and UI acceptance belong to later
milestones and are not claimed by these tests. No active chord is restored from
state. The automated tests ran outside a host. The owner's Cubase routing check
is recorded separately above.

Follow CUBASE_ROUTING_TEST.md and fill the evidence form before closing milestone
1. If Cubase does not expose/record the event output, report observed limits and
discuss alternatives before changing the target or investing in the main UI.
