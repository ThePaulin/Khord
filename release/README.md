# Khord 0.1.0 release candidates

Khord is a MIDI-only VST3. Route its MIDI output to a separate instrument
track in a host that exposes VST3 event output.

| Platform | Installer | Verification |
| --- | --- | --- |
| macOS 12+, Apple Silicon and Intel | [Universal package](Khord-0.1.0-macOS-universal.pkg) | Payload and both architectures verified. Installer unsigned and VST3 ad-hoc signed. |
| Linux x86-64 | [x86-64 archive](Khord-0.1.0-Linux-x86_64.tar.gz) | CTest and installer smoke test passed on an Ubuntu 22.04 x86-64 runner. |
| Linux ARM64 | [ARM64 archive](Khord-0.1.0-Linux-aarch64.tar.gz) | CTest and installer smoke test passed on an Ubuntu 22.04 ARM64 runner. |
| Windows x64 | [Windows Setup](Khord-0.1.0-Windows-x64.exe) | CTest and installer smoke test passed on a Windows Server 2022 x64 runner. Installer unsigned. |

Windows Cubase acceptance remains pending. The manual test covers VST3 scan,
MIDI routing to a separate instrument, generated-MIDI recording, project
reopen, transport, panic, and DPI.

See [installation instructions](../docs/INSTALLING.md),
[artifact checksums](SHA256SUMS), the [installer workflow run](https://github.com/ThePaulin/Khord/actions/runs/48142320466), and the
[Cubase verification protocol](../docs/CUBASE_ROUTING_TEST.md).

The installers are published under the [GNU Affero General Public License,
version 3](../LICENSE). [Corresponding source](../packaging/Corresponding-Source.txt)
