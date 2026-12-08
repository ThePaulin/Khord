# Building Khord

## Toolchain and pins

| Component | Selection | Verification |
| --- | --- | --- |
| Language | C++17, extensions off | Local engine and JUCE builds |
| JUCE | 8.0.18-security; e929d107f59a7d14d826236bbe66fcc4ee46fdc8 | Source/version/licences inspected |
| CMake | 3.31.10 (project minimum 3.22) | Local |
| Windows compiler | Visual Studio 2022, v143 14.44, x64 | Target pin; Windows execution pending |
| Windows SDK | 10.0.26100.0 | Target pin; Windows execution pending |
| Local compiler | Xcode 26.3 (17C529), Apple Clang 17.0.0 (clang-1700.6.4.2), arm64 | Local |
| Local generator | Ninja 1.13.0 | Local |
| Local deployment target | macOS 12.0 | Build target, not oldest-OS runtime testing |

JUCE is fetched only at configure time, by immutable commit; there are no runtime
network services. Engine-only builds have no external code dependencies. CTest
uses tiny in-repo test assertions, with checks enabled in Release too.

## Licences

Khord and its published installers use the GNU Affero General Public License,
version 3. The installers include its text, corresponding-source directions,
and dependency notices. [Khord license](../LICENSE) · [Corresponding source](../packaging/Corresponding-Source.txt) · [Pinned JUCE license](https://github.com/juce-framework/JUCE/blob/e929d107f59a7d14d826236bbe66fcc4ee46fdc8/LICENSE.md)

The bundled [VST3 SDK licence](https://github.com/juce-framework/JUCE/blob/e929d107f59a7d14d826236bbe66fcc4ee46fdc8/modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt)
is MIT and requires retaining its notice. Only VST3 is enabled; no separate
proprietary SDK, assets, audio samples, synth or paid test framework is added.
Other JUCE transitive notices are listed in its LICENSE.md.

## Windows x64

Install VS 2022 Desktop development with C++, the pinned v143 14.44 toolset and
Windows SDK 10.0.26100.0. Install Git and CMake 3.31.10. In a VS developer shell:

```powershell
cmake --preset windows-vs2022
cmake --build --preset windows-vs2022
ctest --preset windows-vs2022
```

The VST3 bundle is at
`build/windows-vs2022/Khord_artefacts/Release/VST3/Khord.vst3`.
This preset selects the static MSVC runtime for the plug-in so the module
can load without a separate Visual C++ Redistributable install.
[CMake runtime options](https://cmake.org/cmake/help/v3.31/variable/CMAKE_MSVC_RUNTIME_LIBRARY.html)
There is no post-build installation. For the manual Cubase gate, use the
`windows-routing-probe` configure/build/test preset. It builds
`build/windows-routing-probe/Khord_artefacts/Release/VST3/Khord Routing Probe.vst3`
with the original probe identity and behavior.

The Windows workflows run build and CTest. Cubase requires a separate test
session using [the manual protocol](CUBASE_ROUTING_TEST.md).

## Portable engine only

```sh
cmake --preset engine
cmake --build --preset engine
ctest --preset engine
```

With Clang/GCC, use a separate sanitizer build:

```sh
cmake -S . -B build/sanitized -G Ninja -DKHORD_BUILD_PLUGIN=OFF -DKHORD_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build/sanitized
ctest --test-dir build/sanitized --output-on-failure
```

The local AddressSanitizer runtime hung before entering `main`, also for an
independent hello-world executable. UBSan alone was used as the available local
sanitizer check:

```sh
cmake -S . -B build/ubsan -G Ninja -DKHORD_BUILD_PLUGIN=OFF -DKHORD_SANITIZERS=ON -DKHORD_SANITIZER_SET=undefined -DCMAKE_BUILD_TYPE=Debug
cmake --build build/ubsan
ctest --test-dir build/ubsan --output-on-failure
```

The macOS ASan runtime still timed out in milestone 6. The same four engine
suites passed together under ASan and UBSan in Ubuntu 22.04 ARM64.

## Local macOS verification

```sh
cmake -S . -B build/local -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build build/local --parallel 4
ctest --test-dir build/local --output-on-failure
```

For an already downloaded exact checkout, add
`-DFETCHCONTENT_SOURCE_DIR_JUCE=/absolute/path/to/JUCE` to configuration. Verify
`git -C /absolute/path/to/JUCE rev-parse HEAD` matches the commit above; this
FetchContent development override bypasses the normal dependency pin.

This session put `/private/tmp/khord-build-tools/bin` on PATH, used its `cmake`
and `ctest`, and set
`-DCMAKE_MAKE_PROGRAM=/private/tmp/khord-build-tools/bin/ninja`, with the JUCE
override `/private/tmp/khord-juce-8.0.18`. These tools are temporary and are not
project dependencies. A Mac binary cannot establish Windows/Cubase compatibility.

## Linux

On Ubuntu 22.04, install a C++17 compiler, pkg-config, Ninja, CMake 3.31.10
and the JUCE desktop dependencies used by this project.

```sh
sudo apt-get install build-essential pkg-config ninja-build libfreetype6-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxi-dev libxrandr-dev libxrender-dev xvfb xauth
cmake -S . -B build/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux-release --parallel 2
xvfb-run -a ctest --test-dir build/linux-release --output-on-failure
```

See [INSTALLING.md](INSTALLING.md) for installer creation.
