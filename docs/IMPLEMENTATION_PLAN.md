# Milestone status

| Milestone | Status | Evidence |
| --- | --- | --- |
| 1. Scaffold and Windows Cubase routing | Scaffold verified. The project owner verified MIDI routing in Windows Cubase. Generated-MIDI recording remains open. | [Probe results](MILESTONE_1_RESULTS.md), [manual test](CUBASE_ROUTING_TEST.md) |
| 2. Harmony and note lifecycle | Implemented and locally tested. | [Engine results](MILESTONE_2_RESULTS.md) |
| 3. Performance editor and settings | Implemented and locally tested. Windows host DPI and resize checks are in milestone 6. | [Editor results](MILESTONE_3_RESULTS.md) |
| 4. Scheduling, suggestions and history | Implemented and locally tested. | [Performance results](MILESTONE_4_RESULTS.md) |
| 5. Presets and project state | Implemented and locally tested. Cubase project save/reopen is in milestone 6. | [Preset results](MILESTONE_5_RESULTS.md) |
| 6. Integration and packaging | Windows, macOS, and Linux installer candidates are available. Remaining Windows Cubase checks include recording, project restoration, and DPI. | [Integration results](MILESTONE_6_RESULTS.md), [installation](INSTALLING.md) |
| 7. Offline orchestration | Implemented and locally tested. Native drag and file dialogs inside a DAW remain manual checks. | [Workflow](../UI_SPEC.md#orchestration), [acceptance checks](../TESTING.md#orchestration-acceptance) |
| 8. Progression suggestions | Implemented and locally tested. | [Chord behavior](../CHORD_ENGINE.md#progression-suggestions), [acceptance checks](../TESTING.md#progression-and-midi-learn-acceptance) |
| 9. MIDI Learn | Implemented and locally tested. Physical hardware and Cubase checks remain open. | [MIDI behavior](../CHORD_ENGINE.md#midi-learn), [acceptance checks](../TESTING.md#progression-and-midi-learn-acceptance) |
| 10. Melody Palette | Implemented. Tests passed on macOS, Windows and both Linux architectures. Native drag into a DAW still needs host verification. | [Palette workflow and research](../UI_SPEC.md#melody-palette), [acceptance checks](../TESTING.md#melody-palette-acceptance), [installers](../release/README.md) |

The project owner approved editor and later milestone implementation while
the Windows Cubase check was pending. The probe retains its distinct VST3
identity and reproducible build. Written requirements govern behavior and
the reference images guided the styling.

The owner approved placing available [installer candidates](../release/README.md)
in the release folder while Windows acceptance was pending. Host testing still
needs to establish whether Cubase records those routed events, restores project
settings, and handles Windows display scaling and editor resize.


## Orchestration verification

The engine and JUCE processor tests exercise four-part and monophonic sketches,
sustained voices, octave and unison doubling, countermelody, mood changes,
instrument ranges and MIDI file round trips. The editor test uses the same JUCE
file-drop callback as native drops, checks malformed-file recovery, and
verifies the workflow at 840 × 680. Local macOS Release passed all six CTest
suites. The engine passed all five suites under UBSan. A macOS smoke test
passed a MIDI file URL through the Cocoa drag destination and generated an
exportable score. Dragging into a Windows Cubase instance, native file dialogs
in a DAW, and reimport remain manual checks.

The installer workflow passed CTest and packaging checks on macOS universal,
Windows x64, Linux x86-64 and Linux ARM64. The refreshed installers and
SHA-256 checksums are in [release](../release/README.md).

## Progression and MIDI Learn verification

The macOS universal Release build passed all six CTest suites. The engine
passed all five suites under UBSan. The tests cover the cadence positions,
automatic wrap at the configured length, reset with a held chord, the
840 × 680 editor layout, MIDI Learn conflict decisions, channel-specific
assignments, event ordering, CC filtering, and preset and project migration.

A macOS editor smoke test exercised the right-click menu with simulated MIDI
input and verified Cancel, Proceed, control activation, and Unset. A local
VST3 host smoke test restored a learned CC from project state, checked
channel-specific interception and same-block velocity changes, and confirmed
the changed value was saved. The existing CC passthrough and note routing
smoke test also passed. Testing the two new features with physical hardware
in Windows Cubase remains open.

The [installer workflow](https://github.com/ThePaulin/Khord/actions/runs/49116969254)
passed CTest and packaging checks for all four [release installers](../release/README.md).
