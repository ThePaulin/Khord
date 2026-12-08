# Milestone 6 integration results

The product is a silent instrument-class VST3 with MIDI input and output. The
Windows Cubase acceptance remains pending. The macOS and Linux candidates are
available in the [release folder](../release/README.md).

| Check | Evidence |
| --- | --- |
| macOS Apple Silicon Debug | Five CTest suites passed, including the processor and editor harness. |
| Sanitized engine | Four macOS UBSan suites passed. Four Linux ARM64 ASan/UBSan suites passed. The macOS ASan runtime timed out. |
| Universal macOS Release | Built both Intel and Apple Silicon slices. The unsigned package was expanded and its payload, architectures, dependency notices and ad-hoc VST3 signature were checked. |
| Ubuntu 22.04 ARM64 Release | Five CTest suites passed under Xvfb. The installer passed extract, install, reinstall and byte-for-byte payload checks. |
| Ubuntu 22.04 x86-64 Release | Built under Rosetta in the Linux VM with GCC 11.4 and Release `-O2`. Four engine suites passed. The wrapper generated its manifest and the installer passed install, reinstall and payload checks. The processor/editor harness ran on macOS and Linux ARM64. |
| Windows x64 Release and Setup | The preset requests static MSVC runtime linking. The CI smoke test compares the installed module, manifest, and notices against the build inputs by SHA-256. Native build and installer execution pending. |
| Windows Cubase | Scan, generated-event output, MIDI recording, host reopen, transport/panic and host DPI checks pending. |

The processor harness checks dense trigger blocks, UI overflow, output buffer
stability, release ordering, a held physical note surviving editor release,
transport stop and a seek while playing, and preset recall while notes are
sounding. The pure engine tests cover all 2,048 physical trigger identities,
every MIDI root, deterministic scheduling and history playback. The editor
was inspected at its default logical dimensions and at its minimum width, and
the JUCE harness exercises 100%, 150% and 200% scale factors. Windows DPI
scaling and size negotiation require a Windows DAW window.

The pinned JUCE wrapper reserves 2,048 bytes for its MIDI buffer. The callback
writes at most 224 short events occupying 2,016 bytes. Dense supported input
can trigger a fail-closed release above 12 events per block. The processor
also bounds the scan of consumed input and its editor queue. Delayed
performance events use a reserved budget. Notes can only reach the downstream
instrument while the host provides processing callbacks. JUCE and DAW code
outside the owned callback may have separate allocation behavior.

## Windows acceptance remaining

Run the [routing probe protocol](CUBASE_ROUTING_TEST.md) first. With the release
build of **Khord**, repeat scan and routing, verify silent audio and generated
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
