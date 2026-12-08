#!/bin/sh
set -eu
bundle=Khord.vst3
arch=__KHORD_ARCH__
if [ "$(uname -s)" != Linux ] || [ "$(uname -m)" != "$arch" ]; then
    printf 'This installer requires Linux %s.\n' "$arch" >&2
    exit 1
fi

here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
destination=${1:-"$HOME/.vst3"}
if [ ! -f "$here/$bundle/Contents/$arch-linux/Khord.so" ]; then
    printf 'Extract the full archive before running this installer.\n' >&2
    exit 1
fi
mkdir -p -- "$destination"
staging=$(mktemp -d -- "$destination/.khord.XXXXXXXX")
target=$destination/$bundle
cleanup() {
    if [ -e "$staging/previous" ] || [ -L "$staging/previous" ]; then
        if [ ! -e "$target" ] && [ ! -L "$target" ]; then
            if ! mv -T -- "$staging/previous" "$target"; then
                printf 'Previous installation is preserved at %s/previous.\n' "$staging" >&2
                return
            fi
        fi
    fi
    rm -rf -- "$staging"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
cp -a -- "$here/$bundle" "$staging/$bundle"
if [ -e "$target" ] || [ -L "$target" ]; then
    mv -T -- "$target" "$staging/previous"
fi
mv -T -- "$staging/$bundle" "$target"
printf 'Installed %s. Rescan VST3 plug-ins in your host.\n' "$target"
