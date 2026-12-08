# Khord 0.1.0 release candidates

Khord is a MIDI-only VST3. Route its MIDI output to a separate instrument
track in a host that exposes VST3 event output.

| Platform | Installer | Verification |
| --- | --- | --- |
| macOS 12+, Apple Silicon and Intel | [Universal package](Khord-0.1.0-macOS-universal.pkg) | Payload and both architectures verified. Installer unsigned and VST3 ad-hoc signed. |
| Linux x86-64 | [x86-64 archive](Khord-0.1.0-Linux-x86_64.tar.gz) | Installation and reinstallation verified in an emulated Ubuntu 22.04 environment. |
| Linux ARM64 | [ARM64 archive](Khord-0.1.0-Linux-aarch64.tar.gz) | Installation and reinstallation verified on Ubuntu 22.04 ARM64. |
| Windows x64 | Pending | Native build and installer smoke test pending. |

Windows Cubase acceptance remains pending. The manual test covers VST3 scan,
MIDI routing to a separate instrument, generated-MIDI recording, project
reopen, transport, panic, and DPI.

See [installation instructions](../docs/INSTALLING.md),
[artifact checksums](SHA256SUMS), and the
[Cubase verification protocol](../docs/CUBASE_ROUTING_TEST.md).

The installers are published under the [GNU Affero General Public License,
version 3](../LICENSE). [Corresponding source](../packaging/Corresponding-Source.txt)
