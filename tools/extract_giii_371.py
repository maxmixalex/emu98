"""Read selected GIII 3.71 firmware from an owned Windows update package, offline.

Python 3.11+. No Windows runtime, installer execution or network access.
This reader is intentionally restricted to the listed release hashes.
"""

import argparse
import hashlib
import struct
import zlib
from pathlib import Path

EXE = "72bb826c1202dd715d1c13811eaaaeaa14a2655efe7282e63b9cafe93466cc3c"
MSI = "0a8ce4ab814734d0981b4d9664980787caa29d4fa42c397ceb5d3ed35e3e5447"
DLL = "ee940b1d265cef7e3c3ed0544452d32b8608a7c332bb717e275fa3e1b08d5327"
# RCDATA 3070, 3071 and 3072. Offsets are valid only in the exact DLL above.
# The updater inserts one extra compressed byte after the first 0x2ff6.
MODELS = {
    "graph35e-ii": (
        2785528,
        1975263,
        0x39,
        "835A",
        "d65d6667ee437a0b45b709224488a4b98b9ea3b7b284215aab9d19fa06b82552",
    ),
    "fx-9860giii": (
        4760792,
        1971158,
        0xC2,
        "837A",
        "af66d764cdfecf16822040a08f5ae537c9614004342117be2d2737ad6a02624c",
    ),
    "fx-9750giii": (
        6731952,
        1972655,
        0x79,
        "838A",
        "c1823c9984f153ee29c6d4fdb14070948b4fb6b065b7a4dec888e184508eaf19",
    ),
}


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def unpack_installer(exe: bytes) -> bytes:
    # InstallShield ISSetupStream entry. Archive layout reference:
    # https://github.com/lifenjoiner/ISx
    entry = 0x1450B9
    name_len, packed_len = struct.unpack_from("<I6xI", exe, entry)
    offset = entry + 48
    name = exe[offset : offset + name_len].decode("utf-16le").encode("ascii")
    offset += name_len
    packed = exe[offset : offset + packed_len]
    mask = bytes(c ^ 0xFF ^ b"\x13\x35\x86\x07"[i % 4] for i, c in enumerate(name))
    block = (mask * (1024 // len(mask) + 1))[:1024]
    swap = bytes((n >> 4) | ((n & 15) << 4) for n in range(256))
    decoded = bytearray()
    for start in range(0, len(packed), 1024):
        chunk = packed[start : start + 1024].translate(swap)
        decoded.extend(
            (int.from_bytes(chunk) ^ int.from_bytes(block[: len(chunk)])).to_bytes(len(chunk))
        )
    return zlib.decompress(decoded)


def read_dll(msi: bytes) -> bytes:
    # MSI compound file v3, regular sector chain for ISSetupFile.SetupFile2.
    def sector(index: int) -> bytes:
        return msi[512 * (index + 1) : 512 * (index + 2)]

    fat_ids = list(struct.unpack_from("<109I", msi, 76))
    next_table, count = struct.unpack_from("<II", msi, 68)
    for _ in range(count):
        *more, next_table = struct.unpack("<128I", sector(next_table))
        fat_ids.extend(more)
    fat_size = int.from_bytes(msi[44:48], "little")
    fat = b"".join(sector(i) for i in fat_ids[:fat_size])
    # Directory entry in this release's MSI, authenticated by its hash.
    start, size = struct.unpack_from("<IQ", msi, 2969472 + 116)
    data = bytearray()
    while len(data) < size:
        data.extend(sector(start))
        start = int.from_bytes(fat[start * 4 : start * 4 + 4], "little")
    return bytes(data[:size])


def extract(source: Path, model: str) -> bytes:
    if source.stat().st_size not in (13983112, 18592768, 8903784):
        raise ValueError("Unexpected file size for the Windows GIII 3.71 update")
    data = source.read_bytes()
    if digest(data) == EXE:
        data = unpack_installer(data)
    if digest(data) == MSI:
        data = read_dll(data)
    if digest(data) != DLL:
        raise ValueError("Unknown or damaged updater. Check the 3.71 package SHA-256")
    start, size, extra, board, expected = MODELS[model]
    resource = data[start : start + size]
    stream = (
        bytes.fromhex("1f8b0800000000000400")
        + resource[:0x2FF6]
        + bytes([extra])
        + resource[0x2FF6:]
    )
    image = zlib.decompress(stream, wbits=31)  # Verify gzip CRC32 and ISIZE.
    if (
        len(image) != 0x3B0000
        or digest(image) != expected
        or bytes(c & 127 for c in image[0x300:0x304]) != board.encode()
    ):
        raise ValueError("Unexpected GIII firmware identity")
    return image


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "update", type=Path, help="Original 3.71 Windows EXE, MSI or OSupdateDLL.dll"
    )
    parser.add_argument("model", choices=MODELS)
    parser.add_argument("output", type=Path, help="New firmware prefix file for Emu98")
    args = parser.parse_args()
    try:
        image = extract(args.update, args.model)
        with args.output.open("xb") as output:
            output.write(image)
    except (OSError, ValueError, zlib.error) as error:
        parser.error(str(error))
    print(f"{digest(image)}  {args.output}")


if __name__ == "__main__":
    main()
