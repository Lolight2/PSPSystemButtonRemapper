#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PSPDEV/bin:$PATH"
export PYTHONDONTWRITEBYTECODE=1
out=.build/latest
mkdir -p "$out"
cc -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
    -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie \
    -I. -idirafter "$(psp-config --pspsdk-path)/include" remap.c tests/test_remap.c -o "$out/test_remap"
"$out/test_remap"
bash tests/build.sh
for ext in elf prx; do
    "${PYTHON:-python3}" tests/psp_smoke.py "$out/psp/SystemButtonRemapper.elf" "$out/psp/SystemButtonRemapper.$ext"
done
