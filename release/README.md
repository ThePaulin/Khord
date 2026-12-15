# Khord 0.3.0 installers

Khord is a MIDI-only VST3. Route its event output to an instrument in a host
that exposes VST3 MIDI output. In **Palette** or **Orchestration**, choose
**Shared Preview** for one channel or **Per-Voice Routing** for separate
parts and layers. **Pause** releases preview notes and holds the position.
The amber playhead follows the imported tempo and meter.

Select a Palette card or an Orchestration part to open the shared note editor.
Play, Save or Export, and Drag MIDI use the edited notes. Palette saves its
edits with the project and last local workspace. Orchestration keeps its
edits for the lifetime of the plug-in instance.

[Playback and editor controls](../UI_SPEC.md#midi-previews-and-note-editing) · [Verification and manual DAW procedure](../docs/MIDI_PREVIEW_RESULTS.md)

| Platform | Installer | Verification |
| --- | --- | --- |
| macOS 12+, Apple Silicon and Intel | [0.3.0 universal package](Khord-0.3.0-macOS-universal.pkg) | Release CTest, both CPU slices, payload comparison, signature verification, and VST3 host smoke tests on both slices passed. Package Installer execution on an isolated volume required administrator credentials. |
| Linux x86-64 | [0.3.0 x86-64 archive](Khord-0.3.0-Linux-x86_64.tar.gz) | Release CTest and two installer runs passed on Ubuntu 22.04 x86-64. The installed module matches the archive. |
| Linux ARM64 | [0.3.0 ARM64 archive](Khord-0.3.0-Linux-aarch64.tar.gz) | Release CTest and two installer runs passed on Ubuntu 22.04 ARM64. The installed module matches the archive. |
| Windows x64 | [0.3.0 Windows Setup](Khord-0.3.0-Windows-x64.exe) | All seven Release CTest suites passed. Setup installed into an isolated location and its payload matched the build. [Windows CI job](https://github.com/ThePaulin/Khord/actions/runs/49627228544/job/152838251833) |

The macOS installer is unsigned and its VST3 is ad-hoc signed. The Windows
installer is unsigned. Ardour 8.4 on Linux ARM64 passed the shared
and per-voice preview, solo, playhead, and native MIDI drag checks. The
project owner handles Cubase host testing manually after the updated
Windows installer is available on GitHub.

[Installation instructions](../docs/INSTALLING.md) · [SHA-256 checksums](SHA256SUMS) · [License](../LICENSE) · [Corresponding source](../packaging/Corresponding-Source.txt)
