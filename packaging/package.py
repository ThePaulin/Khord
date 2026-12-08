#!/usr/bin/env python3
"""Create one installer from a native VST3 build and its pinned JUCE source."""

import argparse
import json
from pathlib import Path
import platform
import re
import shutil
import struct
import subprocess
import tarfile
import tempfile


ROOT = Path(__file__).resolve().parent
PRODUCT_VERSION = re.search(
    r"project\(Khord VERSION ([0-9.]+) ", (ROOT.parent / "CMakeLists.txt").read_text()
).group(1)


def verify_bundle(bundle, system):
    if bundle.name != "Khord.vst3":
        raise ValueError("Pass the full product Khord.vst3 directory.")
    moduleinfo = (bundle / "Contents/Resources/moduleinfo.json").read_text(encoding="utf-8-sig")
    # The VST3 manifest format permits trailing commas.
    manifest = json.loads(re.sub(r",(?=\s*[}\]])", "", moduleinfo))
    if manifest.get("Name") != "Khord" or manifest.get("Version") != PRODUCT_VERSION:
        raise ValueError("The artifact and source product versions differ.")
    contents = bundle / "Contents"
    if system == "Darwin":
        executable = contents / "MacOS/Khord"
        subprocess.run(["codesign", "--verify", "--deep", "--strict", str(bundle)], check=True)
        architectures = subprocess.check_output(["lipo", "-archs", str(executable)], text=True).split()
        if set(architectures) != {"x86_64", "arm64"}:
            raise ValueError("Build both arm64 and x86_64 for the macOS installer.")
        return "universal"
    if system == "Windows":
        executable = contents / "x86_64-win/Khord.vst3"
        with executable.open("rb") as module:
            if module.read(2) != b"MZ":
                raise ValueError("The Windows module is missing its PE header.")
            module.seek(0x3C)
            module.seek(struct.unpack("<I", module.read(4))[0])
            if module.read(6) != b"PE\0\0\x64\x86":
                raise ValueError("The Windows module must be built for x64.")
        return "x64"
    arch = platform.machine()
    machine_ids = {"x86_64": 62, "aarch64": 183}
    if arch not in machine_ids:
        raise ValueError("Package on a supported Linux builder.")
    with (contents / f"{arch}-linux/Khord.so").open("rb") as module:
        header = module.read(20)
        if header[:6] != b"\x7fELF\x02\x01" or int.from_bytes(header[18:20], "little") != machine_ids[arch]:
            raise ValueError("The Linux module does not match the builder architecture.")
    return arch


def package(bundle, juce, output, inno):
    system = platform.system()
    arch = verify_bundle(bundle, system)
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="khord-package-") as temporary:
        stage = Path(temporary)
        notices = stage / "Licenses"
        notices.mkdir()
        shutil.copyfile(ROOT.parent / "LICENSE", notices / "AGPL-3.0.txt")
        shutil.copyfile(ROOT / "Corresponding-Source.txt", notices / "Corresponding-Source.txt")
        shutil.copyfile(juce / "LICENSE.md", notices / "JUCE.md")
        sdk = juce / "modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt"
        shutil.copyfile(sdk, notices / "VST3-SDK.txt")
        if system == "Darwin":
            plugin_dir = stage / "Library/Audio/Plug-Ins/VST3"
            plugin_dir.mkdir(parents=True)
            shutil.copytree(bundle, plugin_dir / bundle.name, symlinks=True)
            resources = stage / "Library/Application Support/Khord"
            resources.mkdir(parents=True)
            shutil.move(str(notices), resources / "Licenses")
            product = output / f"Khord-{PRODUCT_VERSION}-macOS-{arch}.pkg"
            subprocess.run(["pkgbuild", "--root", str(stage), "--identifier", "org.khord.plugin",
                            "--version", PRODUCT_VERSION, "--install-location", "/", str(product)], check=True)
        else:
            shutil.copytree(bundle, stage / bundle.name, symlinks=True)
            if system == "Windows":
                product = output / f"Khord-{PRODUCT_VERSION}-Windows-{arch}.exe"
                subprocess.run([inno, f"/DProductVersion={PRODUCT_VERSION}", f"/DStaging={stage}",
                                f"/DOutputFolder={output}", str(ROOT / "Windows.iss")], check=True)
                if not product.is_file():
                    raise ValueError("The Windows installer output is missing.")
            elif system == "Linux":
                installer = stage / "install.sh"
                installer.write_text((ROOT / "install-linux.sh").read_text().replace("__KHORD_ARCH__", arch))
                installer.chmod(0o755)
                product = output / f"Khord-{PRODUCT_VERSION}-Linux-{arch}.tar.gz"
                with tarfile.open(product, "w:gz") as archive:
                    for item in sorted(stage.iterdir()):
                        archive.add(item, arcname=f"Khord/{item.name}")
            else:
                raise ValueError("Package from Windows, macOS or Linux.")
    return product


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bundle", required=True, type=Path)
    parser.add_argument("--juce", required=True, type=Path)
    parser.add_argument("--output", default=Path("build/installer-candidates"), type=Path)
    parser.add_argument("--inno", default=r"C:\Program Files (x86)\Inno Setup 6\ISCC.exe")
    args = parser.parse_args()
    print(package(args.bundle.resolve(), args.juce.resolve(), args.output.resolve(), args.inno))


if __name__ == "__main__":
    main()
