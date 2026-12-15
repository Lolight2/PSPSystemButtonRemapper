#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PSPDEV/bin:$PATH"
out=.build/latest/psp
mkdir -p "$out"
for file in Makefile exports.exp system_button_remapper.c remap.c remap.h; do
    cp "$file" "$out/"
done
make --no-print-directory -C "$out" -j2 > .build/latest/build.log 2>&1 || {
    tail -40 .build/latest/build.log
    exit 1
}
psp-size "$out/SystemButtonRemapper.elf"
sha256sum "$out/SystemButtonRemapper.prx"
