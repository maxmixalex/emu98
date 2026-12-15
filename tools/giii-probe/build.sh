#!/bin/sh
# Freestanding native GIII probe. No copyrighted firmware or vendor libraries.
set -eu
cd "$(dirname "$0")"
CROSS=${CROSS:-sh-elf-}
out=${1:-build}
mkdir -p "$out"
arch=-m3
if [ "${E98_SH3_ASSEMBLE_FALLBACK:-0}" = 1 ]; then arch=-m4; fi
flags="$arch -mb -Os -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra -Werror"
"${CROSS}gcc" $flags -std=c11 -S probe.c -o "$out/probe.s"
prefix=
if grep -q '^_e98_probe:' "$out/probe.s"; then prefix=_; fi
"${CROSS}gcc" $flags -E -x assembler-with-cpp \
    -DE98_ENTRY="${prefix}e98_probe" -DE98_CLEAR="${prefix}clear" \
    -DE98_SHOW="${prefix}show" -DE98_PRINT="${prefix}print" \
    -DE98_KEY="${prefix}get_key" -DE98_CREATE="${prefix}create" \
    -DE98_OPEN="${prefix}open_file" -DE98_CLOSE="${prefix}close_file" \
    -DE98_WRITE="${prefix}write_file" -DE98_READ="${prefix}read_file" \
    -DE98_SIZE="${prefix}file_size" entry.S -o "$out/entry.s"
"${CROSS}as" -big --isa=sh3 "$out/probe.s" -o "$out/probe.o"
"${CROSS}as" -big --isa=sh3 "$out/entry.s" -o "$out/entry.o"
"${CROSS}ld" -EB -T ../rom-dumper/native.ld "$out/entry.o" "$out/probe.o" -o "$out/probe.elf"
"${CROSS}nm" -u "$out/probe.elf" >"$out/undefined.txt"
test ! -s "$out/undefined.txt"
"${CROSS}objcopy" -O binary "$out/probe.elf" "$out/probe.bin"
python3 ../rom-dumper/pack_native.py "$out/probe.bin" "$out/E98PROBE.G1A"
python3 - "$out/E98PROBE.G1A" <<'PY'
from pathlib import Path
import sys
p = Path(sys.argv[1])
data = bytearray(p.read_bytes())
data[32:40] = b"@E98PRB\0"
data[0x1d4:0x1dc] = b"E98Probe"
p.write_bytes(data)
PY
