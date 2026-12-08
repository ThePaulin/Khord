# Milestone status

| Milestone | Status | Evidence |
| --- | --- | --- |
| 1. Scaffold and Windows Cubase routing | Scaffold verified. Windows Cubase routing and MIDI recording pending. | [Probe results](MILESTONE_1_RESULTS.md), [manual test](CUBASE_ROUTING_TEST.md) |
| 2. Harmony and note lifecycle | Implemented and locally tested. | [Engine results](MILESTONE_2_RESULTS.md) |
| 3. Performance editor and settings | Implemented and locally tested. Windows host DPI and resize checks are in milestone 6. | [Editor results](MILESTONE_3_RESULTS.md) |
| 4. Scheduling, suggestions and history | Implemented and locally tested. | [Performance results](MILESTONE_4_RESULTS.md) |
| 5. Presets and project state | Implemented and locally tested. Cubase project save/reopen is in milestone 6. | [Preset results](MILESTONE_5_RESULTS.md) |
| 6. Integration and packaging | Installer candidates and integration evidence are tracked below. Native Windows/Cubase acceptance remains pending. | [Integration results](MILESTONE_6_RESULTS.md), [installation](INSTALLING.md) |

The project owner approved editor and later milestone implementation while
the Windows Cubase check is pending. The probe retains its distinct VST3
identity and reproducible build. Written requirements govern behavior and
the reference images guided the styling.

The owner approved placing available [installer candidates](../release/README.md)
in the release folder while Windows acceptance is pending. Cubase still
needs to expose generated VST3 events for routing to a second track, record
those events and restore project settings correctly. Windows host DPI and
resize tests also need results.
