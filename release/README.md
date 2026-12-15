# Khord 0.3.1 installers

Khord is a MIDI-only VST3. Route its event output to an instrument in a host
that exposes VST3 MIDI output.

Palette and Orchestration share a piano roll with mouse editing, a velocity
lane, and a draggable preview playhead. Click Play again to pause or resume.
Choose a MIDI channel beside each Palette clip or Orchestration part, or
use **Shared Preview** to route them to the same instrument. Harmonized
Palette clips offer separate melody and harmony channels. Save and Drag
MIDI use the edited notes and keep their export channels.

[Editor and playback controls](../UI_SPEC.md#midi-previews-and-note-editing) · [Verification results](../docs/MIDI_PREVIEW_RESULTS.md) · [Windows and Linux build jobs](https://github.com/ThePaulin/Khord/actions/runs/49641133027)

| Platform | Installer | Verification |
| --- | --- | --- |
| macOS 12+, Apple Silicon and Intel | [Universal package](Khord-0.3.1-macOS-universal.pkg) | Release tests, package expansion, strict plug-in signature, and VST3 host smoke tests on both slices passed. |
| Linux x86-64 | [x86-64 archive](Khord-0.3.1-Linux-x86_64.tar.gz) | Release tests and isolated installation passed. The installed module matched the archive. |
| Linux ARM64 | [ARM64 archive](Khord-0.3.1-Linux-aarch64.tar.gz) | Release tests and isolated installation passed. The installed module matched the archive. |
| Windows x64 | [Windows Setup](Khord-0.3.1-Windows-x64.exe) | Release tests and isolated Setup installation passed. The installed VST3 and license files matched the build. |

The macOS installer is unsigned and its VST3 is ad-hoc signed. The Windows
installer is unsigned. The project owner runs Cubase host tests after the
Windows installer is available on GitHub.

[Installation instructions](../docs/INSTALLING.md) · [SHA-256 checksums](SHA256SUMS) · [License](../LICENSE) · [Corresponding source](../packaging/Corresponding-Source.txt)
