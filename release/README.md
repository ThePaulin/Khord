# Khord 0.3.7 installers

These 0.3.7 installers were built from commit
[`1395ee0`](https://github.com/ThePaulin/Khord/commit/1395ee02bc0819a2e85d45f9ac401929dac089dc).
**Individual players** now follow the section planner's instrument balance
when assigning single-note parts. Overlapping lines can go to separate
players such as **Trumpet 1** and **Trumpet 2** or to numbered string divisi.
Preview and MIDI export give each player its own lane. [20-piece balance benchmark](../docs/benchmark/individual-players/BALANCE.md)

Khord is a MIDI-only VST3. Route its event output to an instrument in a host
that exposes VST3 MIDI output.

Open **Orchestration** and select a mood under **Planner · Piano MIDI**
or **Planner · Block chords**. Each group includes the eight evaluated
moods. The planner runs locally in the background.
[Prompt evaluation](../docs/benchmark/MOOD.md)

Try **Adaptive** to follow a piano reduction’s bass movement, register and
note lengths. [Fast passages and section dialogue](../docs/benchmark/DIALOGUE.md)
includes six new MIDI examples. [Earlier scores and test results](../docs/benchmark/README.md)
compare Adaptive with **Symphonic** and **Lyric winds**. Each track can
carry a complete section. **Processional brass** and **Pastoral winds** remain
available for separate lines. Choose
**Chamber (close)**, **Expansive (open)** or **Jazz** for chord progressions.
[Listening examples](../docs/examples/README.md) · [Verification](../docs/ORCHESTRATION.md)

Palette and Orchestration share a piano roll with mouse editing, a velocity
lane, and a draggable preview playhead. Click Play again to pause or resume.
Choose a MIDI channel beside each Palette clip or Orchestration part, or
use **Shared Preview** to route them to the same instrument. Harmonized
Palette clips offer separate melody and harmony channels. Save and Drag
MIDI use the edited notes and keep their export channels.

[Editor and playback controls](../UI_SPEC.md#midi-previews-and-note-editing) · [Verification results](../docs/MIDI_PREVIEW_RESULTS.md) · [Installer build jobs](https://github.com/ThePaulin/Khord/actions/runs/51404879877)

| Platform | Installer | Verification |
| --- | --- | --- |
| macOS 12+, Apple Silicon and Intel | [Universal package](Khord-0.3.7-macOS-universal.pkg) | Release tests, package expansion, strict plug-in signature and both architecture checks passed. |
| Linux x86-64 | [x86-64 archive](Khord-0.3.7-Linux-x86_64.tar.gz) | Release tests and isolated installation passed. The installed module matched the archive. |
| Linux ARM64 | [ARM64 archive](Khord-0.3.7-Linux-aarch64.tar.gz) | Release tests and isolated installation passed. The installed module matched the archive. |
| Windows x64 | [Windows Setup](Khord-0.3.7-Windows-x64.exe) | Release tests and isolated Setup installation passed. The installed VST3 and license files matched the build. |

The macOS installer is unsigned and its VST3 is ad-hoc signed. The Windows
installer is unsigned. The project owner runs Cubase host tests after the
Windows installer is available on GitHub.

[Installation instructions](../docs/INSTALLING.md) · [SHA-256 checksums](SHA256SUMS) · [License](../LICENSE) · [Corresponding source](../packaging/Corresponding-Source.txt)

## 0.3.8 film-scoring candidate

The [film-scoring candidate](https://github.com/ThePaulin/Khord/tree/codex/film-scoring)
adds both octatonic forms, chord plans with sustained bass pedals, Runs
builder, and group piano-roll editing with wheel zoom. The installer build
uses source commit
[`539238c`](https://github.com/ThePaulin/Khord/commit/539238cb147a5ad2090833b1e65eab73581205a2).
[Installer run and artifacts](https://github.com/ThePaulin/Khord/actions/runs/52814071960)

All seven suites passed in a local universal macOS Release build. The
expanded package contained the same plug-in binary as the build, passed
strict VST3 signature verification, and contained both Apple Silicon and
Intel slices. All six engine suites passed with UBSan. The Windows job
builds and smoke-tests Setup before uploading it. Cubase verification is
performed separately by the project owner.
