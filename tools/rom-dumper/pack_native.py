"""Pack the freestanding SH3-compatible companion, using the G1A header format."""

import struct
import sys
from pathlib import Path


def pack(code: bytes) -> bytes:
    code += b"\0" * (len(code) % 2)
    header = bytearray(512)
    size = 512 + len(code)
    if not 0x310 <= size <= 128 * 1024 or size % 2:
        raise ValueError("Invalid native companion code size")
    header[:14] = b"USBPower\xf3\x00\x10\x00\x10\x00"
    header[14] = (size + 0x41) & 255
    header[15] = 1
    struct.pack_into(">I", header, 16, size)
    header[20] = (size + 0xB8) & 255
    struct.pack_into(">H", header, 22, sum(struct.unpack(">8H", code[0x100:0x110])) & 65535)
    header[32:40] = b"@E98DUMP"
    header[48:58] = b"00.06.0000"
    header[60:74] = b"2026.1211.0000"
    header[0x4C:0x90] = bytes.fromhex(
        "eeeca8b08aaaada8ceeaaab082aaa8a0eeece8a00000000000000000154007fc1fc084147fe0442436cfe5447fefd48436c024047fe047fc3fc080e0154000e0000003f8"
    )
    header[0x1D4:0x1DC] = b"E98Dump\0"
    struct.pack_into(">I", header, 0x1F0, size)
    for i in range(32):
        header[i] ^= 255
    return bytes(header) + code


if __name__ == "__main__":
    Path(sys.argv[2]).write_bytes(pack(Path(sys.argv[1]).read_bytes()))
