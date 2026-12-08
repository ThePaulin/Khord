# Milestone status

| Milestone | Status | Evidence |
| --- | --- | --- |
| 1. Scaffold and Windows Cubase routing | Scaffold verified. The project owner verified MIDI routing in Windows Cubase. Generated-MIDI recording remains open. | [Probe results](MILESTONE_1_RESULTS.md), [manual test](CUBASE_ROUTING_TEST.md) |
| 2. Harmony and note lifecycle | Implemented and locally tested. | [Engine results](MILESTONE_2_RESULTS.md) |
| 3. Performance editor and settings | Implemented and locally tested. Windows host DPI and resize checks are in milestone 6. | [Editor results](MILESTONE_3_RESULTS.md) |
| 4. Scheduling, suggestions and history | Implemented and locally tested. | [Performance results](MILESTONE_4_RESULTS.md) |
| 5. Presets and project state | Implemented and locally tested. Cubase project save/reopen is in milestone 6. | [Preset results](MILESTONE_5_RESULTS.md) |
| 6. Integration and packaging | Windows, macOS, and Linux installer candidates are available. Remaining Windows Cubase checks include recording, project restoration, and DPI. | [Integration results](MILESTONE_6_RESULTS.md), [installation](INSTALLING.md) |

The project owner approved editor and later milestone implementation while
the Windows Cubase check was pending. The probe retains its distinct VST3
identity and reproducible build. Written requirements govern behavior and
the reference images guided the styling.

The owner approved placing available [installer candidates](../release/README.md)
in the release folder while Windows acceptance was pending. Host testing still
needs to establish whether Cubase records those routed events, restores project
settings, and handles Windows display scaling and editor resize.
