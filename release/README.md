# Khord 0.2.0 installers

Khord is a MIDI-only VST3. Route its MIDI output to a separate instrument
track in a host that exposes VST3 event output.

Open **Palette** and drop a MIDI melody. Drag or save **Retrograde**,
**Inversion**, **Augmented**, **Diminished**, and **Heroic**, **Sinister**,
**Major**, or **Minor** harmonizations. The source and settings are embedded
in saved projects and recalled from the last local workspace in fresh
instances. [Melody Palette workflow](../UI_SPEC.md#melody-palette)

Turn on **Progression** above the chord suggestions to choose an ending and
a length from one to ten chords. **Reset count** starts a new cycle, and the
count also wraps when you play the last chord. Right-click a performance
control and choose **Learn** or **Unset** to manage MIDI note and CC
assignments. [Progression and MIDI Learn](../UI_SPEC.md#progression-and-midi-learn)

Open **Orchestration** and drop a `.mid` or `.midi` file onto the page, or use
Khord’s captured chord history. The six orchestral moods set the instrument
combination, register, doubling and countermelody. Use **Drag MIDI** beside
any part export or **Export full score** to drop it onto a DAW track that
accepts MIDI files. Close and reopen the same plug-in window to continue
with the current arrangement.
[Orchestration workflow](../UI_SPEC.md#orchestration)

In Performance, **Replay all** becomes **Pause** while history is playing
and **Resume** once paused. Playback continues from the same position.

Open **Suggestions → Mood** for **Wonder**, **Suspense**, **Heroic**,
**Bittersweet**, **Intimate**, and **Uncanny**. Chromatic choices are marked
with an asterisk and offer **Home** after you play them. Suspense can offer
another unresolved choice over the same tonic bass. [Mood behavior](../CHORD_ENGINE.md#mood-suggestions)

Enable **Divisi** in **Play controls** to route the highest pitch to MIDI
channel 1 and each lower pitch to the next channel. Divisi is available in
every play style and sends MIDI Control Change messages, including mod wheel
and sustain, to all 16 output channels. [Divisi](../CHORD_ENGINE.md#divisi) · [Controller routing](../CHORD_ENGINE.md#midi-control-change)

| Platform | Installer | Verification |
| --- | --- | --- |
| macOS 12+, Apple Silicon and Intel | [Universal package](Khord-0.2.0-macOS-universal.pkg) | Release CTest, universal payload inspection and VST3 host smoke tests passed. Installer unsigned and VST3 ad-hoc signed. |
| Linux x86-64 | [x86-64 archive](Khord-0.2.0-Linux-x86_64.tar.gz) | CTest and installer smoke test passed on Ubuntu 22.04 x86-64. |
| Linux ARM64 | [ARM64 archive](Khord-0.2.0-Linux-aarch64.tar.gz) | CTest and installer smoke test passed on Ubuntu 22.04 ARM64. |
| Windows x64 | [Windows Setup](Khord-0.2.0-Windows-x64.exe) | CTest and installer smoke test passed on Windows Server 2022 x64. Installer unsigned. |

The project owner previously verified live MIDI routing in Windows Cubase.
The Palette's eight MIDI exports and state recall passed the automated
tests. A local macOS VST3 host smoke test confirmed recall from the packaged
plug-in. Native Palette and Orchestration drag onto DAW tracks remains
untested in Cubase. Other remaining Cubase checks include Progression and
MIDI Learn with physical hardware, Divisi, MIDI controller routing, mood
suggestions, generated-MIDI recording, project reopen, transport, panic,
and DPI.

See [installation instructions](../docs/INSTALLING.md),
[artifact checksums](SHA256SUMS), the
[Windows and Linux installer jobs for 255576a](https://github.com/ThePaulin/Khord/actions/runs/49392241144),
and the [Cubase verification protocol](../docs/CUBASE_ROUTING_TEST.md).
The macOS job was cancelled. The macOS installer was built and verified
locally from the same source commit.

The installers are published under the [GNU Affero General Public License,
version 3](../LICENSE). [Corresponding source](../packaging/Corresponding-Source.txt)
