# Khord 0.2.0 installers

Khord is a MIDI-only VST3. Route its MIDI output to a separate instrument
track in a host that exposes VST3 event output.

Turn on **Progression** above the chord suggestions to choose an ending and
a length from one to ten chords. **Reset count** starts a new cycle, and the
count also wraps when you play the last chord. Right-click a performance
control and choose **Learn** or **Unset** to manage MIDI note and CC
assignments. [Progression and MIDI Learn](../UI_SPEC.md#progression-and-midi-learn)

Open **Orchestration** and drop a `.mid` or `.midi` file onto the page, or use
Khord’s captured chord history. The six orchestral moods set the instrument
combination, register, doubling and countermelody. Reassign individual
instruments and export one part or a full multitrack MIDI score.
[Orchestration workflow](../UI_SPEC.md#orchestration)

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
| macOS 12+, Apple Silicon and Intel | [Universal package](Khord-0.2.0-macOS-universal.pkg) | Release CTest and universal payload inspection passed. Local MIDI Learn editor and VST3 host smoke tests passed. Installer unsigned and VST3 ad-hoc signed. |
| Linux x86-64 | [x86-64 archive](Khord-0.2.0-Linux-x86_64.tar.gz) | CTest and installer smoke test passed on Ubuntu 22.04 x86-64. |
| Linux ARM64 | [ARM64 archive](Khord-0.2.0-Linux-aarch64.tar.gz) | CTest and installer smoke test passed on Ubuntu 22.04 ARM64. |
| Windows x64 | [Windows Setup](Khord-0.2.0-Windows-x64.exe) | CTest and installer smoke test passed on Windows Server 2022 x64. Installer unsigned. |

The project owner previously verified MIDI routing in Windows Cubase.
Progression and MIDI Learn with physical hardware, orchestration drag and
import, Divisi, MIDI controller routing, and mood suggestions still need a
Cubase session. Other remaining host checks include generated-MIDI recording,
project reopen, transport, panic, and DPI.

See [installation instructions](../docs/INSTALLING.md),
[artifact checksums](SHA256SUMS), the [installer workflow run for c61c803](https://github.com/ThePaulin/Khord/actions/runs/49116969254), and the
[Cubase verification protocol](../docs/CUBASE_ROUTING_TEST.md).

The installers are published under the [GNU Affero General Public License,
version 3](../LICENSE). [Corresponding source](../packaging/Corresponding-Source.txt)
