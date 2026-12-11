#!/bin/sh
# A freestanding G1A; no gint or libc dependency. Run in the pinned SDK image.
set -eu
cd "$(dirname "$0")"
CROSS=${CROSS:-sh-elf-}
mkdir -p build-native
# Some Linux-targeted compilers only support -m4. For offline research, allow
# compiling to assembly, then strictly reassembling with --isa=sh3. Never ship
# a binary whose instructions have not passed the SH3 assembler.
ARCH=-m3
if [ "${E98_SH3_ASSEMBLE_FALLBACK:-0}" = 1 ]; then ARCH=-m4; fi
FLAGS="$ARCH -mb -Os -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie -fno-unwind-tables -fno-asynchronous-unwind-tables -Wall -Wextra -Werror"
"${CROSS}gcc" $FLAGS -std=c11 -S native.c -o build-native/native.s
# Use the compiler's real C symbol convention, including on sh-elf.
PREFIX=
if grep -q '^_e98_native_main:' build-native/native.s; then PREFIX=_; fi
"${CROSS}gcc" $FLAGS -E -x assembler-with-cpp \
    -DE98_C_ENTRY="${PREFIX}e98_native_main" -DE98_CLEAR="${PREFIX}e98_clear" \
    -DE98_SHOW="${PREFIX}e98_show" -DE98_PRINT="${PREFIX}e98_print" \
    -DE98_KEY="${PREFIX}e98_key" -DE98_OPEN="${PREFIX}e98_comm_open" \
    -DE98_CLOSE="${PREFIX}e98_comm_close" -DE98_READ="${PREFIX}e98_comm_read" \
    -DE98_SEND="${PREFIX}e98_comm_send" -DE98_SELECTOR="${PREFIX}e98_comm_selector" \
    native_entry.S -o build-native/entry.s
"${CROSS}as" -big --isa=sh3 build-native/native.s -o build-native/native.o
"${CROSS}as" -big --isa=sh3 build-native/entry.s -o build-native/entry.o
"${CROSS}ld" -EB -T native.ld -Map build-native/E98DUMP.map -o build-native/E98DUMP.elf \
    build-native/entry.o build-native/native.o
"${CROSS}nm" -u build-native/E98DUMP.elf > build-native/undefined.txt
test ! -s build-native/undefined.txt
"${CROSS}objcopy" -O binary build-native/E98DUMP.elf build-native/E98DUMP.bin
"${CROSS}readelf" -h -S -r build-native/E98DUMP.elf > build-native/ELF-header.txt
python3 pack_native.py build-native/E98DUMP.bin E98DUMP-NATIVE.G1A
