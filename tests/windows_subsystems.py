"""Verify the packaged Windows GUI will not allocate a console on launch."""

import struct
import sys
from pathlib import Path


def subsystem(path: Path) -> int:
    with path.open("rb") as stream:
        if stream.read(2) != b"MZ":
            raise ValueError(f"{path}: missing DOS signature")
        stream.seek(0x3C)
        (offset,) = struct.unpack("<I", stream.read(4))
        stream.seek(offset)
        if stream.read(4) != b"PE\0\0":
            raise ValueError(f"{path}: missing PE signature")
        stream.seek(offset + 24)
        header = stream.read(70)
    if len(header) != 70 or struct.unpack_from("<H", header)[0] not in (0x10B, 0x20B):
        raise ValueError(f"{path}: missing PE optional header")
    (value,) = struct.unpack_from("<H", header, 68)
    return int(value)


def main() -> None:
    for arg, expected in zip(sys.argv[1:], (2, 3), strict=True):
        path = Path(arg)
        actual = subsystem(path)
        if actual != expected:
            raise ValueError(f"{path}: subsystem {actual}, expected {expected}")
        print(f"{path}: PE subsystem {actual}")


if __name__ == "__main__":
    main()
