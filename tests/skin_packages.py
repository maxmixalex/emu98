"""Exercise the real Qt skin loader with valid and adversarial ZIP packages."""

import struct
import subprocess
import sys
import tempfile
import warnings
import xml.etree.ElementTree as ET
import zipfile
import zlib
from pathlib import Path


def png(width: int, height: int) -> bytes:
    def chunk(kind: bytes, data: bytes) -> bytes:
        length = struct.pack(">I", len(data))
        crc = struct.pack(">I", zlib.crc32(kind + data))
        return length + kind + data + crc

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    data = zlib.compress((b"\x00" + b"\x70\x80\x90" * width) * height)
    return (
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", data) + chunk(b"IEND", b"")
    )


def test(executable: str, builtin: Path) -> None:
    with zipfile.ZipFile(builtin) as archive:
        members = {name: archive.read(name) for name in archive.namelist()}
    assert set(members) == {"skin.xml", "style.css"}
    xml = ET.fromstring(members["skin.xml"])
    assert xml.attrib["version"] == "4"
    assert len(list(xml.iter("key"))) == 50
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)

        def validate(path: Path, valid: bool) -> None:
            result = subprocess.run(
                [executable, "--validate-skin", str(path)], capture_output=True, timeout=10
            )
            assert (result.returncode == 0) == valid, (
                path.name,
                result.returncode,
                result.stdout,
                result.stderr,
            )

        def write(
            name: str, files: dict[str, bytes], compression: int = zipfile.ZIP_STORED
        ) -> Path:
            path = folder / f"{name}.e98skin"
            with zipfile.ZipFile(path, "w", compression=compression) as archive:
                for member, data in files.items():
                    archive.writestr(member, data)
            return path

        validate(builtin, True)
        xml.attrib.update(
            renderer="image", width="400", height="720", background="assets/face.png", labels="true"
        )
        xml.set("keypad-top", "240")
        for key in xml.iter("key"):
            key.set("x", str(int(key.attrib["x"]) + 40))
            key.set("y", str(int(key.attrib["y"]) + 25))
        image_files = {
            **members,
            "skin.xml": ET.tostring(xml, encoding="utf-8"),
            "assets/face.png": png(400, 720),
        }
        validate(write("image", image_files), True)
        validate(write("traversal", {**members, "../outside": b"bad"}), False)
        validate(write("deflated", members, zipfile.ZIP_DEFLATED), False)
        duplicate = write("duplicate", members)
        with warnings.catch_warnings(), zipfile.ZipFile(duplicate, "a") as archive:
            warnings.simplefilter("ignore", UserWarning)
            archive.writestr("skin.xml", members["skin.xml"])
        validate(duplicate, False)
        corrupt = write("crc", members)
        data = bytearray(corrupt.read_bytes())
        data[data.index(b":root")] ^= 1
        corrupt.write_bytes(data)
        validate(corrupt, False)
        validate(write("css", {**members, "style.css": b":root {--body: url(file:///a);}"}), False)
        validate(
            write("xml", {**members, "skin.xml": b'<!DOCTYPE skin [<!ENTITY x "x">]><skin/>'}),
            False,
        )
        validate(write("png", {**image_files, "assets/face.png": png(401, 720)}), False)
        xml.set("font", "assets/bad.ttf")
        validate(
            write(
                "font",
                {
                    **image_files,
                    "skin.xml": ET.tostring(xml, encoding="utf-8"),
                    "assets/bad.ttf": b"not a font",
                },
            ),
            False,
        )
        first, second = list(xml.iter("key"))[:2]
        for field in ("x", "y", "w", "h"):
            second.set(field, first.attrib[field])
        xml.attrib.pop("font")
        validate(
            write("overlap", {**image_files, "skin.xml": ET.tostring(xml, encoding="utf-8")}), False
        )


def test_vector(executable: str, folder: Path) -> None:
    packages = sorted(folder.glob("*.e98skin"))
    assert len(packages) == 35
    for package in packages:
        with zipfile.ZipFile(package) as archive:
            assert archive.namelist() == ["skin.xml"]
            assert archive.testzip() is None
            xml = ET.fromstring(archive.read("skin.xml"))
            assert xml.attrib["version"] == "5"
            assert len(list(xml.iter("key"))) == 50
    with zipfile.ZipFile(folder / "9860-slim.e98skin") as archive:
        original = archive.read("skin.xml")
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "custom.e98skin"

        def validate(xml: ET.Element, valid: bool) -> None:
            with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_STORED) as archive:
                archive.writestr("skin.xml", ET.tostring(xml, encoding="utf-8"))
            result = subprocess.run(
                [executable, "--validate-skin", str(path)], capture_output=True, timeout=10
            )
            assert (result.returncode == 0) == valid, (result.returncode, result.stderr)

        xml = ET.fromstring(original)
        xml.set("name", "User-made v5")
        colors = xml.find("colors")
        assert colors is not None
        colors.set("shell", "#BBAACC")
        validate(xml, True)
        up = next(key for key in xml.iter("key") if key.attrib["id"] == "UP")
        up.set("cap-path", "M 42 407 L 84 407 L 84 430 L 42 430 Z")
        validate(xml, True)
        up.set("cap-path", "M 0 0 L 10 0 L 0 10 Z")
        validate(xml, False)
        xml = ET.fromstring(original)
        keys = list(xml.iter("key"))
        keys[1].set("id", keys[0].attrib["id"])
        validate(xml, False)


if __name__ == "__main__":
    test(sys.argv[1], Path(sys.argv[2]))
    test_vector(sys.argv[1], Path(sys.argv[3]))
