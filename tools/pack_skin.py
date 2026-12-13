"""Pack a v4 directory or a v5 XML definition and SVG faceplate into ZIP32/STORE."""

import argparse
import re
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

LIMIT = 8 * 1024 * 1024


def pack(source: Path, output: Path) -> None:
    definition = source if source.is_file() else source / "skin.xml"
    if definition.is_symlink():
        raise ValueError("Symlinked skin definition")
    data = definition.read_bytes()
    if not data or len(data) > 64 * 1024 or b"<!DOCTYPE" in data or b"<!ENTITY" in data:
        raise ValueError("Invalid skin XML")
    root = ET.fromstring(data)
    if root.get("version") == "5":
        members = [("skin.xml", data)]
        renderer = root.get("renderer")
        faceplate = source.with_suffix(".svg") if source.is_file() else source / "faceplate.svg"
        style = source.with_suffix(".css") if source.is_file() else source / "style.css"
        if renderer == "svg":
            if (
                faceplate.is_symlink()
                or not faceplate.is_file()
                or not 0 < faceplate.stat().st_size <= 1024 * 1024
            ):
                raise ValueError("Invalid or missing v5 SVG faceplate")
            members.append(("faceplate.svg", faceplate.read_bytes()))
            if style.exists():
                if style.is_symlink() or not 0 < style.stat().st_size <= 16 * 1024:
                    raise ValueError("Invalid v5 CSS palette")
                members.append(("style.css", style.read_bytes()))
        elif renderer != "vector" or faceplate.exists() or style.exists():
            raise ValueError("Unsupported v5 renderer or assets")
        with zipfile.ZipFile(
            output, "x", compression=zipfile.ZIP_STORED, allowZip64=False
        ) as archive:
            for name, content in members:
                info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
                info.external_attr = 0o100644 << 16
                archive.writestr(info, content)
        return
    if source.is_file():
        raise ValueError("Legacy skins must be packed from a directory")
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
    parser.add_argument("--library", action="store_true", help="Pack all XMLs in a source folder")
    args = parser.parse_args()
    if args.library:
        args.output.mkdir(parents=True, exist_ok=True)
        for definition in sorted(args.source.glob("*.xml")):
            pack(definition, args.output / (definition.stem + ".e98skin"))
    else:
        pack(args.source, args.output)


if __name__ == "__main__":
    main()
