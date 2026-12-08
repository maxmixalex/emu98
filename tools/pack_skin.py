"""Pack an Emu98 v4 skin directory into a deterministic ZIP32/STORE archive."""

import argparse
import re
import zipfile
from pathlib import Path

LIMIT = 8 * 1024 * 1024


def pack(source: Path, output: Path) -> None:
    paths = [source / "skin.xml", source / "style.css"]
    assets = source / "assets"
    if assets.exists():
        if assets.is_symlink():
            raise ValueError("Symlinked assets directory")
        for path in sorted(assets.rglob("*")):
            if path.is_symlink():
                raise ValueError("Symlinked skin asset")
            if path.is_file():
                paths.append(path)
    if len(paths) > 32:
        raise ValueError("Too many skin assets")
    members = []
    size = 0
    for path in paths:
        name = path.relative_to(source).as_posix()
        if path.is_symlink() or not re.fullmatch(r"[a-zA-Z0-9._/-]{1,120}", name):
            raise ValueError("Unsafe skin path")
        if any(segment in ("", ".", "..") for segment in name.split("/")):
            raise ValueError("Unsafe skin path")
        length = path.stat().st_size
        size += length + len(name) * 2 + 76
        if length <= 0 or size + 22 > LIMIT:
            raise ValueError("Skin exceeds size limit")
        data = path.read_bytes()
        if len(data) != length:
            raise ValueError("Skin asset changed during read")
        members.append((name, data))
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_STORED, allowZip64=False) as archive:
        for name, data in members:
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    pack(args.source, args.output)


if __name__ == "__main__":
    main()
