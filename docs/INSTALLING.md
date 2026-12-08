# Installing Khord

See the [release folder](../release/README.md) for available installers.
Native builds stage new candidates in `build/installer-candidates`. Keep the
full VST3 bundle together. Quit the
DAW before installing or updating, then rescan VST3 plug-ins. Steinberg
documents the bundle format and scan locations in its
[VST3 Developer Portal](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical%2BDocumentation/Locations%2BFormat/Plugin%2BLocations.html).

| Platform | Package | Destination |
| --- | --- | --- |
| Windows x64 | `Khord-0.1.0-Windows-x64.exe` | The installer uses `C:\Program Files\Common Files\VST3\Khord.vst3` by default |
| macOS 12 or later, Apple Silicon and Intel | `Khord-0.1.0-macOS-universal.pkg` | `/Library/Audio/Plug-Ins/VST3/Khord.vst3` |
| Linux x86-64 or ARM64 | Architecture-specific `.tar.gz` | Extract, then run `Khord/install.sh` to install to `~/.vst3/Khord.vst3` |

The Windows candidate requires a run on a Windows builder. Its installer requests administrator access. Use Windows Apps to
uninstall. The macOS installer is unsigned and the module is ad-hoc signed.
On macOS or Linux, uninstall by removing the installed `Khord.vst3` bundle.
Your per-user presets and preferences are separate from the bundle.

Use a MIDI source for Khord and select its generated event output on the
destination instrument track if your DAW exposes VST3 event output. The
Windows Cubase routing and recording checks remain open. See the
[verification protocol](CUBASE_ROUTING_TEST.md).

## Packaging a local build

Use a Release build and the *same* JUCE checkout it compiled against. For a
standard configure this is the build directory's `_deps/juce-src`. Package
the full product bundle, rather than the routing probe.

```sh
python3 packaging/package.py --bundle /path/to/Khord.vst3 --juce /path/to/juce
```

On Windows, Python and Inno Setup 6 are used to compile the installer. The
package script accepts `--inno` if `ISCC.exe` is installed elsewhere. On
macOS, use `pkgbuild` and build both `arm64` and `x86_64` with a 12.0
deployment target. Linux packaging uses Python and a native ELF build.
Linux packages use Ubuntu 22.04 as the build baseline. VST3 loading also
requires the desktop libraries used by JUCE and the DAW's display session.

The GitHub Actions installer workflow builds and tests each target, checks
the installed or expanded payload, and uploads installer candidates. See
[build and licensing details](BUILDING.md) and
[integration evidence](MILESTONE_6_RESULTS.md) for actual verification status.
