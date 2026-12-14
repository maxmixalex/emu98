# SPDX-License-Identifier: GPL-3.0-only
"""Inspect local monochrome ClassPad updater payloads without running Windows code.

This reader accepts an extracted SZDD stream, an OSupdateDLL PE, or its ZIP.
It never reconstructs missing flash bytes or labels a PVOS update as a ROM.
"""

import argparse
import hashlib
import json
import struct
import zipfile
import zlib
from collections.abc import Iterator
from pathlib import Path

MAX_BYTES = 64 * 1024 * 1024
SZDD = b"SZDD\x88\xf0\x27\x33A"
PVOS = b"CASIOPVOS200U"


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def span(data: bytes, at: int, size: int) -> bytes:
    require(0 <= at <= at + size <= len(data), "Truncated or invalid data range")
    return data[at : at + size]


def u16(data: bytes, at: int) -> int:
    return int.from_bytes(span(data, at, 2), "little")


def u32(data: bytes, at: int) -> int:
    return int.from_bytes(span(data, at, 4), "little")


def decode_szdd(data: bytes) -> bytes:
    require(data.startswith(SZDD), "Unsupported SZDD header")
    size = u32(data, 10)
    require(0 < size <= MAX_BYTES, "Invalid SZDD output length")
    window = bytearray(b" " * 4096)
    cursor, pos = 4080, 14
    output = bytearray()
    while len(output) < size:
        flags = span(data, pos, 1)[0]
        pos += 1
        for bit in range(8):
            if flags & (1 << bit):
                value = span(data, pos, 1)[0]
                pos += 1
                output.append(value)
                window[cursor] = value
                cursor = (cursor + 1) & 4095
            else:
                lo, hi = span(data, pos, 2)
                pos += 2
                offset = lo | ((hi & 0xF0) << 4)
                count = (hi & 15) + 3
                require(len(output) + count <= size, "SZDD copy exceeds declared length")
                for i in range(count):
                    value = window[(offset + i) & 4095]
                    output.append(value)
                    window[cursor] = value
                    cursor = (cursor + 1) & 4095
            if len(output) == size:
                break
    require(pos == len(data), "Unexpected SZDD trailing data")
    return bytes(output)


def decode_resource(data: bytes) -> bytes:
    """Raw DEFLATE with a little-endian CRC32/ISIZE trailer, not bare zlib."""
    require(len(data) >= 10, "Truncated DEFLATE resource")
    inflater = zlib.decompressobj(-15)
    output = inflater.decompress(data, MAX_BYTES + 1)
    require(inflater.eof and len(output) <= MAX_BYTES, "Incomplete or oversized DEFLATE stream")
    require(len(inflater.unused_data) == 8, "Expected eight-byte DEFLATE trailer")
    crc, size = struct.unpack("<II", inflater.unused_data)
    actual = zlib.crc32(output)
    require(size == len(output) and crc == actual,
            f"DEFLATE integrity mismatch: size {len(output):#x}/{size:#x}, CRC {actual:08x}/{crc:08x}")
    return output


def rcdata(data: bytes) -> Iterator[tuple[int, int, bytes]]:
    """Locate numeric RCDATA entries using the PE resource tree, not offset guesses."""
    require(data[:2] == b"MZ", "Expected PE file")
    pe = u32(data, 0x3C)
    require(span(data, pe, 4) == b"PE\0\0", "Invalid PE signature")
    count, optional = u16(data, pe + 6), pe + 24
    optional_size = u16(data, pe + 20)
    require(0 < count <= 96 and optional_size >= 120 and u16(data, optional) == 0x10B,
            "Expected PE32 with resource directory")
    require(u32(data, optional + 92) >= 3, "Missing PE resource directory")
    sections = []
    for i in range(count):
        at = optional + optional_size + i * 40
        rva, length, file_at = struct.unpack("<III", span(data, at + 12, 12))
        span(data, file_at, length)
        sections.append((rva, length, file_at))

    def from_rva(rva: int, length: int) -> bytes:
        for start, size, file_at in sections:
            if start <= rva <= rva + length <= start + size:
                return span(data, file_at + rva - start, length)
        raise ValueError("PE RVA outside raw sections")

    rva, size = struct.unpack("<II", span(data, optional + 112, 8))
    require(16 <= size <= MAX_BYTES, "Invalid resource directory length")
    tree = from_rva(rva, size)

    def entries(at: int) -> Iterator[tuple[int, int]]:
        n = u16(tree, at + 12) + u16(tree, at + 14)
        require(n <= 4096, "Too many resource entries")
        return struct.iter_unpack("<II", span(tree, at + 16, n * 8))

    for kind, directory in entries(0):
        if kind != 10 or not directory & 0x80000000:
            continue
        for rid, langs in entries(directory & 0x7FFFFFFF):
            if rid not in (3069, 3070) or not langs & 0x80000000:
                continue
            for lang, leaf in entries(langs & 0x7FFFFFFF):
                if lang & 0x80000000 or leaf & 0x80000000:
                    continue
                addr, length = struct.unpack("<II", span(tree, leaf, 8))
                require(0 < length <= MAX_BYTES, "Invalid resource length")
                yield rid, lang, from_rva(addr, length)


def inputs(path: Path) -> Iterator[tuple[str, bytes]]:
    require(path.stat().st_size <= MAX_BYTES, "Input exceeds 64 MiB")
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as archive:
            dlls = [entry for entry in archive.infolist()
                    if entry.filename.rsplit("/", 1)[-1].lower() == "osupdatedll.dll"]
            require(len(dlls) == 1 and dlls[0].file_size <= MAX_BYTES,
                    "Expected one bounded OSupdateDLL.dll member")
            yield from ((f"rc{rid}-{lang}", raw) for rid, lang, raw in rcdata(archive.read(dlls[0])))
        return
    data = path.read_bytes()
    if data.startswith(SZDD):
        yield "pvos", data
    elif data.startswith(b"MZ"):
        yield from ((f"rc{rid}-{lang}", raw) for rid, lang, raw in rcdata(data))
    else:
        raise ValueError("Expected extracted SZDD, updater DLL or ZIP")


def inspect(path: Path, output: Path | None) -> int:
    records: list[dict[str, str | int]] = []
    decoded: dict[str, bytes] = {}
    failed = False
    for label, data in inputs(path):
        report: dict[str, str | int] = {"resource": label, "compressed_bytes": len(data),
                                       "compressed_sha256": hashlib.sha256(data).hexdigest()}
        try:
            require(label not in decoded, "Duplicate firmware resource")
            if label == "pvos":
                image = decode_szdd(data)
                require(image.startswith(PVOS), "Not a ClassPad PVOS update container")
                report["format"] = "PVOS update; length checked, no flash checksum asserted"
            else:
                image = decode_resource(data)
                report["format"] = "CRC32 and size checked DEFLATE resource; layout not qualified"
            report.update(decoded_bytes=len(image), sha256=hashlib.sha256(image).hexdigest())
            decoded[label] = image
        except (ValueError, zlib.error) as exc:
            report["error"] = str(exc)
            failed = True
        records.append(report)
    require(bool(records), "No supported ClassPad firmware resources found")
    print(json.dumps(records, indent=2))
    if failed:
        return 1
    if output is not None:
        output.mkdir(parents=True, exist_ok=False)
        for label, image in decoded.items():
            with (output / (label + ".bin")).open("xb") as stream:
                stream.write(image)
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--output", type=Path, help="New directory; omit for inspection only")
    args = parser.parse_args()
    try:
        return inspect(args.input, args.output)
    except (OSError, ValueError, struct.error, zipfile.BadZipFile, zlib.error) as exc:
        parser.exit(1, f"classpad-firmware: {exc}\n")


if __name__ == "__main__":
    raise SystemExit(main())
