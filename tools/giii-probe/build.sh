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
build_addin() (
out=$1
mkdir -p "$out"
"${CROSS}gcc" $flags -std=c11 -S "$2" -o "$out/probe.s"
prefix=
if grep -q '^_e98_probe:' "$out/probe.s"; then prefix=_; fi
"${CROSS}gcc" $flags -E -x assembler-with-cpp ${6:-} \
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
python3 ../rom-dumper/pack_native.py "$out/probe.bin" "$out/$3.G1A"
python3 - "$out/$3.G1A" "$4" "$5" <<'PY'
from pathlib import Path
import sys
p = Path(sys.argv[1])
data = bytearray(p.read_bytes())
data[32:40] = sys.argv[2].encode("ascii").ljust(8, b"\0")
data[0x1d4:0x1dc] = sys.argv[3].encode("ascii").ljust(8, b"\0")
# 30x17 menu bitmaps, four bytes per scanline. The shared packer
# supplies the ROM dumper's icon by default.
icons = {
    "E98Q": "01ddd80001155400019dd40001055c0001ddcc00000000001f8fc7e0205028102f532bd029532a5029532a5029532a5029532a502f532bd0205028101f8fc7e000000000",
    "E98Probe": "1dddd9801155554019ddd980105515401ddd1580000000000ffe0000080100000bff0000080100400bf1002008017ff00bf10020080100400ffe00000000000000000000",
}
data[0x4c:0x90] = bytes.fromhex(icons["E98Q" if sys.argv[3] in ("E98BUS", "E98ADC") else sys.argv[3]])
p.write_bytes(data)
PY
)
if [ "${E98_HW_ONLY:-0}" != 1 ]; then
build_addin "$out" probe.c E98PROBE @E98PRB E98Probe
build_addin "$out/q" port_q.c E98Q @E98Q E98Q -DE98_Q_ONLY
cp "$out/q/E98Q.G1A" "$out/E98Q.G1A"
fi
build_addin "$out/hardware" hardware.c E98BUS @E98BUS E98BUS -DE98_Q_ONLY
cp "$out/hardware/E98BUS.G1A" "$out/E98BUS.G1A"
build_addin "$out/adc" adc.c E98ADC @E98ADC E98ADC -DE98_Q_ONLY
cp "$out/adc/E98ADC.G1A" "$out/E98ADC.G1A"
