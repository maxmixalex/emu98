"""Independently decode the generated GIF (including palette changes and merged delays)."""

import subprocess
import sys
import tempfile
from pathlib import Path


def test(executable: str) -> None:
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "lcd.gif"
        subprocess.run([executable, str(path)], check=True)
        data = path.read_bytes()
    assert data[:6] == b"GIF89a"
    assert data[6:10] == b"\x80\x00\x40\x00"
    assert data[13:32] == b"\x21\xff\x0bNETSCAPE2.0\x03\x01\x00\x00\x00"
    offset = 32
    frames = []
    while data[offset] == 0x21:
        assert data[offset : offset + 4] == b"\x21\xf9\x04\x04"
        delay = int.from_bytes(data[offset + 4 : offset + 6], "little")
        offset += 8
        assert data[offset : offset + 10] == b"\x2c\x00\x00\x00\x00\x80\x00\x40\x00\x80"
        palette = data[offset + 10 : offset + 16]
        assert data[offset + 16] == 2
        offset += 17
        compressed = bytearray()
        while (size := data[offset]) != 0:
            compressed.extend(data[offset + 1 : offset + 1 + size])
            offset += size + 1
        offset += 1
        # A complete small GIF LZW decoder, independent of the encoder's clear policy.
        table = [bytes([i]) for i in range(4)] + [b"", b""]
        previous = b""
        width = 3
        bit = 0
        pixels = bytearray()
        while bit + width <= len(compressed) * 8:
            chunk = compressed[bit // 8 : bit // 8 + 3]
            code = (int.from_bytes(chunk, "little") >> (bit % 8)) & ((1 << width) - 1)
            bit += width
            if code == 4:
                table = table[:6]
                previous = b""
                width = 3
                continue
            if code == 5:
                break
            current = table[code] if code < len(table) else previous + previous[:1]
            pixels.extend(current)
            if previous:
                table.append(previous + current[:1])
                if len(table) == 1 << width:
                    width += 1
            previous = current
        else:
            raise AssertionError("Missing end code")
        assert len(pixels) == 8192
        frames.append((delay, palette, [i for i, pixel in enumerate(pixels) if pixel]))
    assert data[offset:] == b"\x3b"
    assert frames == [
        (30, bytes.fromhex("fedcba123456"), [0, 7, 8191]),
        (5, bytes.fromhex("98d2ff000000"), [1, 6, 8191]),
    ]


if __name__ == "__main__":
    test(sys.argv[1])
