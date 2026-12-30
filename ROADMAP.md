# Milestones
1. Inspect repo; pin toolchain, scaffold JUCE/CMake VST3 and tests; prove MIDI event routing with simple note-to-triad in Cubase before investing in UI. If no Windows/Cubase access, supply reproducible manual test and mark pending.
2. Pure harmony/voicing engine, keyswitch state, note lifecycle and sustain/auto bass. Unit tests first.
3. Interactive resizable main editor, keyboard feedback, settings and mappings. Validate keyboard and mouse equivalence.
4. Strum/arp scheduler, humanization, suggestions and bounded history/replay with timing option.
5. Versioned preset library/import/export and host state, preset manager UI.
6. Host integration, DPI, stress tests, packaging; evaluate optional MIDI drag and drop. Document limitations and installation. Do not mark milestones complete without evidence.
7. Offline orchestration page with MIDI file drop, chord-history input, mood-based voice extraction and individual or multitrack MIDI export.
8. Cadence-aware progression suggestions, live chord counting, and manual and automatic reset.
9. MIDI Learn for performance controls, with conflict confirmation, state restoration, and refreshed installers.
10. Offline Melody Palette with MIDI import and export, four melodic transformations, four harmonizations, and workspace recall.
11. Host-routed MIDI previews for Palette and Orchestration, with synchronized playback position and solo.
12. Shared note editor, edit-aware preview and export, and refreshed installers. [Verification](docs/MIDI_PREVIEW_RESULTS.md)
13. DAW-style piano roll, seekable MIDI previews, Play/Pause transport, and individual clip routing. [Acceptance](TESTING.md#midi-preview-and-editing)
14. The [model-based orchestration planner](docs/benchmark/MOOD.md) ships in 0.3.7 for piano and block chords. The offline benchmark covers eight moods. Host playback performance under load remains open.
15. Shared piano-roll group selection, editing and pointer-centred wheel zoom.
16. Octatonic harmony and editable chord plans with sustained pedal tones for orchestration.
17. Scale Runs builder with exact endpoints, note counts, directional contours and MIDI export.
