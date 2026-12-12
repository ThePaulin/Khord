# Milestone 6 integration results

The product is a silent instrument-class VST3 with MIDI input and output. The
project owner verified Windows Cubase routing. Windows, macOS, and Linux
installers are available in the [release folder](../release/README.md).

| Check | Evidence |
| --- | --- |
| macOS Apple Silicon Debug | Five CTest suites passed, including the processor and editor harness. |
| Sanitized engine | Four macOS UBSan suites passed. Four Linux ARM64 ASan/UBSan suites passed. The macOS ASan runtime timed out. |
| Universal macOS Release | Built both Intel and Apple Silicon slices. The unsigned package was expanded and its payload, architectures, dependency notices and ad-hoc VST3 signature were checked. |
| Ubuntu 22.04 ARM64 Release | CTest, installer execution and byte-for-byte module verification passed on the native Ubuntu 22.04 ARM64 runner. [CI job](https://github.com/ThePaulin/Khord/actions/runs/48142320466/job/147747020859) |
| Ubuntu 22.04 x86-64 Release | CTest, installer execution and byte-for-byte module verification passed on the native Ubuntu 22.04 x86-64 runner. [CI job](https://github.com/ThePaulin/Khord/actions/runs/48142320466/job/147747020493) |
| Windows x64 Release and Setup | Visual Studio 2022 build and CTest passed on the Windows Server 2022 runner. Inno Setup compiled the installer, which ran successfully and installed the module, manifest and notices with matching SHA-256 hashes. [CI job](https://github.com/ThePaulin/Khord/actions/runs/48142320466/job/147747020826) |
| Windows Cubase | MIDI routing verified by the project owner. Scan details, MIDI recording, host reopen, transport/panic and host DPI checks pending. |

The processor harness checks dense trigger blocks, UI overflow, output buffer
stability, release ordering, a held physical note surviving editor release,
transport stop and a seek while playing, and preset recall while notes are
sounding. The pure engine tests cover all 2,048 physical trigger identities,
every MIDI root, deterministic scheduling and history playback. The editor
was inspected at its default logical dimensions and at its minimum width, and
the JUCE harness exercises 100%, 150% and 200% scale factors. Windows DPI
scaling and size negotiation require a Windows DAW window.

The pinned JUCE wrapper reserves 2,048 bytes for its MIDI buffer. Chord playback
writes at most 224 short events occupying 2,016 bytes, with a fail-closed
release above 12 playable input events per block. Free Play in 0.2.0 allows up
to 128 note events per block. Its processor reserves space during preparation
for releases of all 2,048 MIDI note addresses and defers excess events across
the VST3 per-callback event limit. The processor also bounds the input scan and
editor queue. Delayed performance events use a reserved budget. Notes can only
reach the downstream instrument while the host provides processing callbacks.
JUCE and DAW code outside the owned callback may have separate allocation behavior.

The 0.2.0 macOS Debug and universal Release builds passed all five CTest
suites. The four engine suites also passed with UBSan on macOS. The processor
tests exercise the editor's C5 Only and Free Play controls, project state
round trips, and all-channel panic. See the [0.2.0 installer checks](https://github.com/ThePaulin/Khord/actions/runs/48158350333).

The installer refresh for the C5 Only labels and editor preferences was
built from [source commit `d9ca643`](https://github.com/ThePaulin/Khord/commit/d9ca643929550a3105e50f8bfc25a6398a9b3d7c).
Windows x64 and both Ubuntu 22.04 architectures passed CTest and installer
smoke tests on [GitHub Actions](https://github.com/ThePaulin/Khord/actions/runs/48817492021).
The published macOS package came from a local universal Release build that
passed all five CTest suites. The expanded package contained the built VST3
and license notices. The VST3 passed code-signature and architecture checks.
The [release checksums](../release/SHA256SUMS) cover all four files. Cubase
host tests remain pending for this refresh.

## MIDI CC pass-through

Khord now routes CC 0–127 alongside its notes. Controller traffic has a
separate budget from notes. The processor scans up to 2,048 incoming MIDI
events per callback. If notes and CCs together exceed the VST3 output limit
of 2,048 events, the processor reserves space for notes and drops excess CCs.
The original routing probe keeps its milestone 1 behavior.

Five CTest suites passed in macOS Debug and universal Release. The processor
tests exercised all controller numbers, channel filtering, same-sample order,
and mixed bursts at the event limit. Four engine suites passed
under UBSan. A standalone VST3 host harness loaded the macOS Release bundle
and verified all 128 controller numbers through the VST3 MIDI parameter input
and event output, a second CC64 value in the same block, a generated C-major
triad and silent audio. The test also passed against the bundle extracted
from the published macOS installer. All four installer jobs passed.
[Installer workflow](https://github.com/ThePaulin/Khord/actions/runs/48911382217)

Windows Cubase controller routing remains pending.

## Windows acceptance remaining

Use the [routing protocol](CUBASE_ROUTING_TEST.md) to record the host and build
details. With the release build of **Khord**, verify silent audio and generated
MIDI recording, and reopen a project with edited settings and a nondefault
mapping. Check 100%, 150% and 200% Windows display scaling with the editor at
minimum and default sizes. Test tab navigation, switching windows while
holding a note, stop, bypass, and removal at multiple block sizes. Record the
Cubase version and exact settings alongside successful or failed observations.

## Optional MIDI drag evaluation

History contains the chord pitches, velocity, and optional relative timing
needed for a future Standard MIDI File export. Dragging a temporary MIDI file
would run from the editor thread. Adding it depends on verifying that Cubase
accepts the drop on a destination MIDI track and preserves channel, timing,
velocity and note-off events. The current build offers history replay.
