# Khord 0.2.0 installers

Khord is a MIDI-only VST3. Route its MIDI output to a separate instrument
track in a host that exposes VST3 event output.

This installer refresh forwards all 128 MIDI Control Change numbers, including
mod wheel and sustain, to the destination instrument. The on-screen keyboard
highlights the root of each visible chord suggestion in green, with the
strongest highlight on the first choice. [Controller routing](../CHORD_ENGINE.md#midi-control-change) · [Suggestion highlights](../UI_SPEC.md#ui-specification)

| Platform | Installer | Verification |
| --- | --- | --- |
| macOS 12+, Apple Silicon and Intel | [Universal package](Khord-0.2.0-macOS-universal.pkg) | Release CTest, payload, and both architectures verified. Installer unsigned and VST3 ad-hoc signed. |
| Linux x86-64 | [x86-64 archive](Khord-0.2.0-Linux-x86_64.tar.gz) | CTest and installer smoke test passed on Ubuntu 22.04 x86-64. |
| Linux ARM64 | [ARM64 archive](Khord-0.2.0-Linux-aarch64.tar.gz) | CTest and installer smoke test passed on Ubuntu 22.04 ARM64. |
| Windows x64 | [Windows Setup](Khord-0.2.0-Windows-x64.exe) | CTest and installer smoke test passed on Windows Server 2022 x64. Installer unsigned. |

The project owner previously verified MIDI routing in Windows Cubase. MIDI
controller routing and mood suggestions still need a Cubase session. Other
remaining host checks include generated-MIDI recording, project reopen,
transport, panic, and DPI.

See [installation instructions](../docs/INSTALLING.md),
[artifact checksums](SHA256SUMS), the [installer workflow run](https://github.com/ThePaulin/Khord/actions/runs/48911382217), and the
[Cubase verification protocol](../docs/CUBASE_ROUTING_TEST.md).

The installers are published under the [GNU Affero General Public License,
version 3](../LICENSE). [Corresponding source](../packaging/Corresponding-Source.txt)
