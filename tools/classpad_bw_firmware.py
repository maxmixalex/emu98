# SPDX-License-Identifier: GPL-3.0-only
"""Inspect local monochrome ClassPad updater payloads without running Windows code.

This reader accepts an extracted SZDD stream, an OSupdateDLL PE, or its ZIP.
It never reconstructs missing flash bytes or labels a PVOS update as a ROM.
"""

import argparse
import hashlib
import json
import re
import struct
import zipfile
import zlib
from collections.abc import Iterator
from pathlib import Path

MAX_BYTES = 64 * 1024 * 1024
SZDD = b"SZDD\x88\xf0\x27\x33A"
PVOS = b"CASIOPVOS200U"
RESTORE_OFFSET = 0x2FF6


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
    require(
        size == len(output) and crc == actual,
        f"DEFLATE integrity mismatch: size {len(output):#x}/{size:#x}, CRC {actual:08x}/{crc:08x}",
    )
    return output


def restore_candidates(data: bytes) -> tuple[int, ...]:
    """Find the omitted-byte constants in the updater's x86 executable section.

    The documented Casio updater restores a gzip header and one byte at
    stream offset 0x2ff6. Match the adjacent insert-and-advance instructions,
    not arbitrary bytes in resources. Each candidate still needs CRC/ISIZE.
    Reference: https://the6p4c.github.io/2018/01/15/hacking-the-gc-part-1.html
    """
    pe = u32(data, 0x3C)
    count, optional_size = u16(data, pe + 6), u16(data, pe + 20)
    require(0 < count <= 96, "Invalid PE section count")
    candidates: set[int] = set()
    # MOV byte ptr [ESI+2ff6h],imm8; PUSH reg; ADD ESI,2ff7h.
    pattern = rb"\xc6\x86\xf6\x2f\x00\x00(.)[\x50-\x57]\x81\xc6\xf7\x2f\x00\x00"
    for i in range(count):
        at = pe + 24 + optional_size + i * 40
        size, offset = struct.unpack("<II", span(data, at + 16, 8))
        if u32(data, at + 36) & 0x20000000:
            for match in re.finditer(pattern, span(data, offset, size), re.DOTALL):
                candidates.add(match.group(1)[0])
    require(len(candidates) <= 8, "Ambiguous updater restore constants")
    return tuple(sorted(candidates))


def recover_resource(data: bytes, candidates: tuple[int, ...]) -> tuple[bytes, int | None]:
    """Accept intact streams or a unique verified restoration from PE constants."""
    try:
        return decode_resource(data), None
    except (ValueError, zlib.error) as error:
        if len(data) <= RESTORE_OFFSET + 8 or not candidates:
            raise
        valid = []
        for byte in candidates:
            restored = data[:RESTORE_OFFSET] + bytes([byte]) + data[RESTORE_OFFSET:]
            try:
                valid.append((decode_resource(restored), byte))
            except (ValueError, zlib.error):
                continue
        if len(valid) != 1:
            raise ValueError(f"No unique verified updater restoration: {error}") from error
        return valid[0]


def rcdata(data: bytes) -> Iterator[tuple[int, int, bytes]]:
    """Locate numeric RCDATA entries using the PE resource tree, not offset guesses."""
    require(data[:2] == b"MZ", "Expected PE file")
    pe = u32(data, 0x3C)
    require(span(data, pe, 4) == b"PE\0\0", "Invalid PE signature")
    count, optional = u16(data, pe + 6), pe + 24
    optional_size = u16(data, pe + 20)
    require(
        0 < count <= 96 and optional_size >= 120 and u16(data, optional) == 0x10B,
        "Expected PE32 with resource directory",
    )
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


def pe_inputs(data: bytes) -> Iterator[tuple[str, bytes, tuple[int, ...]]]:
    # rcdata validates the PE; defer the code scan until a valid resource exists.
    candidates: tuple[int, ...] | None = None
    for rid, lang, raw in rcdata(data):
        if candidates is None:
            candidates = restore_candidates(data)
        yield f"rc{rid}-{lang}", raw, candidates


def inputs(path: Path) -> Iterator[tuple[str, bytes, tuple[int, ...]]]:
    require(path.stat().st_size <= MAX_BYTES, "Input exceeds 64 MiB")
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as archive:
            dlls = [
                entry
                for entry in archive.infolist()
                if entry.filename.rsplit("/", 1)[-1].lower() == "osupdatedll.dll"
            ]
            require(
                len(dlls) == 1 and dlls[0].file_size <= MAX_BYTES,
                "Expected one bounded OSupdateDLL.dll member",
            )
            yield from pe_inputs(archive.read(dlls[0]))
        return
    data = path.read_bytes()
    if data.startswith(SZDD):
        yield "pvos", data, ()
    elif data.startswith(b"MZ"):
        yield from pe_inputs(data)
    else:
        raise ValueError("Expected extracted SZDD, updater DLL or ZIP")


def inspect(path: Path, output: Path | None) -> int:
    records: list[dict[str, str | int]] = []
    decoded: dict[str, bytes] = {}
    failed = False
    for label, data, candidates in inputs(path):
        report: dict[str, str | int] = {
            "resource": label,
            "compressed_bytes": len(data),
            "compressed_sha256": hashlib.sha256(data).hexdigest(),
        }
        try:
            require(label not in decoded, "Duplicate firmware resource")
            if label == "pvos":
                image = decode_szdd(data)
                require(image.startswith(PVOS), "Not a ClassPad PVOS update container")
                report["format"] = "PVOS update; length checked, no flash checksum asserted"
            else:
                image, restored = recover_resource(data, candidates)
                if restored is not None:
                    report["restored_offset"] = RESTORE_OFFSET
                    report["restored_byte"] = restored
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
