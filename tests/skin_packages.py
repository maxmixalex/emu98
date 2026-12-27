"""Exercise the real Qt skin loader with valid and adversarial ZIP packages."""

import json
import plistlib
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
    assert xml.attrib["version"] == "4" and xml.attrib["keyboard-layout"] == "fx-9860"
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


def check_profiles(data: Path) -> dict[str, set[str]]:
    themes = list((data / "editor").glob("*.e98editor"))
    assert len(themes) >= 3
    for path in themes:
        theme = plistlib.loads(path.read_bytes())
        assert theme["name"]
        base = theme["settings"][0]["settings"]
        assert base["background"] != base["foreground"]
        scopes = {rule["scope"] for rule in theme["settings"] if "scope" in rule}
        assert {"variable", "variable.parameter", "entity.name.function"} <= scopes

    layouts: dict[str, set[str]] = {}
    for path in (data / "hotkey").glob("*.e98hotkey"):
        profile = json.loads(path.read_text(encoding="utf-8"))
        assert profile["format"] == "e98hotkey" and profile["version"] == 1
        bindings = profile["bindings"]
        keys = [key for shortcuts in bindings.values() for key in shortcuts]
        assert len(keys) == len(set(keys))
        assert all(len(shortcuts) <= 2 for shortcuts in bindings.values())
        layout = profile["keyboard-layout"]
        if layout == "fx-cg100":
            assert bindings["ON"] == ["F10"] and bindings["AC"] == ["End"]
            assert bindings["HOME"] == ["Home"] and bindings["BACK"] == ["Esc"]
            assert bindings["OK"] == ["Space"] and bindings["CATALOG"] == ["F2"]
        assert layout not in layouts
        layouts[layout] = set(bindings)
    assert set(layouts) == {"fx-9860", "fx-9860-slim", "fx-fd10", "fx-cg100"}
    return layouts


def test_vector(executable: str, folder: Path) -> None:
    layouts = check_profiles(Path(executable).resolve().parent / "data")
    packages = sorted(folder.glob("*.e98skin"))
    assert len(packages) == 56
    cg_variants = {
        "fxcg10": "cg10",
        "fxcg10-school": "cg10",
        "fxcg20": "cg20",
        "fxcg20-au": "cg20au",
        "fxcg20-cn": "cg20cn",
        "fxcg50": "cg50",
        "fxcg100": "cg100",
        "fx1augraph": "fx1au",
        "graphmathplus": "graphmathplus",
        "fxcg50-school": "cg50",
        "fxcg50-au": "cg50au",
        "graph90e": "graph90e",
    }
    color_profiles = set(cg_variants.values())
    assert cg_variants.keys() <= {package.stem for package in packages}
    for package in packages:
        with zipfile.ZipFile(package) as archive:
            assert set(archive.namelist()) == {"skin.xml", "faceplate.svg"}
            assert archive.testzip() is None
            xml = ET.fromstring(archive.read("skin.xml"))
            assert xml.attrib["keyboard-layout"] == (
                "fx-cg100"
                if xml.attrib["profile"] in {"cg100", "graphmathplus", "fx1au"}
                else "fx-fd10"
                if xml.attrib["profile"] == "fx-fd10-pro"
                else "fx-9860-slim"
                if xml.attrib["housing"] == "slim"
                else "fx-9860"
            )
            assert {k.attrib["id"] for k in xml.iter("key")} == layouts[
                xml.attrib["keyboard-layout"]
            ]
            assert xml.attrib["version"] == "5" and xml.attrib["renderer"] == "svg"
            assert len(list(xml.iter("key"))) == (41 if package.stem == "fd10-pro" else 50)
            lcd = xml.find("lcd")
            assert lcd is not None
            x, y, w, h = (int(lcd.attrib[k]) for k in ("x", "y", "w", "h"))
            ax, ay, aw, ah = (
                int(lcd.attrib[k]) for k in ("active-x", "active-y", "active-w", "active-h")
            )
            if xml.attrib["profile"] in color_profiles:
                assert cg_variants.pop(package.stem) == xml.attrib["profile"]
                assert abs(aw * 224 - ah * 396) <= 396
                keys = list(xml.iter("key"))
                assert len({key.attrib["id"] for key in keys}) == 50
                for key in keys:
                    if key.attrib["role"] == "soft":
                        kx, kw, col = (int(key.attrib[k]) for k in ("x", "w", "column"))
                        assert abs(kx + kw / 2 - (ax + aw * (col + 0.5) / 6)) <= 1
                if package.stem.endswith("-school"):
                    assert xml.attrib["finish"] == "School Property"
                    assert xml.attrib["display-marking"] == "SCHOOL PROPERTY"
                if package.stem == "fxcg20-cn":
                    assert [
                        key.attrib["shift_legend"] for key in keys if key.attrib["role"] == "soft"
                    ] == ["追踪", "缩放", "查看窗", "草图", "图解", "图→表"]
                validate_color = subprocess.run(
                    [executable, "--validate-skin", str(package)], capture_output=True, timeout=15
                )
                assert validate_color.returncode == 0, validate_color.stderr
            else:
                assert aw == 2 * ah
            assert aw >= 128 and ah >= 64
            assert x <= ax and y <= ay and ax + aw <= x + w and ay + ah <= y + h
            svg = ET.fromstring(archive.read("faceplate.svg"))
            assert svg.tag == "{http://www.w3.org/2000/svg}svg"
            assert svg.attrib["viewBox"] == f"0 0 {xml.attrib['width']} {xml.attrib['height']}"
            if xml.attrib["profile"] in color_profiles:
                ids = {node.attrib["id"]: node for node in svg.iter() if node.get("id")}
                assert not svg.findall(".//{*}text")
                assert not svg.findall(".//{*}image")
                if xml.attrib["profile"] in {"cg100", "fx1au", "graphmathplus"}:
                    names = {key.attrib["id"] for key in xml.iter("key")}
                    assert {
                        "HOME",
                        "ON",
                        "AC",
                        "OK",
                        "BACK",
                        "PREVTAB",
                        "NEXTTAB",
                        "FORMAT",
                    } <= names
                    assert not names.intersection({"MENU", "F1", "AC/ON"})
                    assert len([name for name in ids if name.startswith("cap-")]) == 50
                    continue
                ac_on = ids["ac-on-legend"]
                assert [node.get("id") for node in ac_on] == ["ac-on-ac", "ac-on-suffix"]
                assert len(ids["a-lock-legend"]) > 1
                assert len(ids["fd-shift-legend"]) > 1
                fitted_legends = [
                    node.attrib["transform"]
                    for ident, node in ids.items()
                    if ident.startswith("legend-fit-")
                ]
                assert len(fitted_legends) >= 100
                assert any("scale(0.83)" in transform for transform in fitted_legends)
                assert any("scale(0.88)" in transform for transform in fitted_legends)
                if xml.attrib["profile"] in {"cg10", "cg20", "cg20au", "cg20cn"}:
                    assert any("rotate(6)" in transform for transform in fitted_legends)
                    assert any("rotate(-6)" in transform for transform in fitted_legends)
                    # The seam may curve independently, but both surfaces must
                    # use the same continuous outer-side and bottom boundary.
                    fascia = ids["lower-fascia"][0].attrib["d"]
                    lower_boundary = fascia.split(" C ", 1)[1].removesuffix(" Z")
                    assert lower_boundary in xml.attrib["face-path"]
                    assert all(f"numeric-band-{i}" in ids for i in range(1, 5))
                    numeric = [
                        key
                        for key in xml.iter("key")
                        if key.attrib["role"] in {"number", "power", "execute"}
                    ]
                    assert len(numeric) == 20
                    previous_width = 320
                    for row in range(4):
                        band = [key for key in numeric if int(key.attrib["row"]) == row]
                        assert len(band) == 5
                        widths = [int(key.attrib["w"]) for key in band]
                        # All five columns follow the taper, not just 0 and EXE.
                        assert max(widths) - min(widths) <= 1
                        assert sum(widths) < previous_width
                        previous_width = sum(widths)
                        assert len({key.attrib["y"] for key in band}) == 1
                        left = [int(key.attrib["x"]) for key in band]
                        right = [x + w for x, w in zip(left, widths, strict=True)]
                        assert left[0] + right[-1] == int(xml.attrib["width"])
                        assert right[:-1] == left[1:]
                    cap_paths = {node.get("d") for node in svg.iter()}
                    for key in xml.iter("key"):
                        if key.attrib["role"] in {"number", "power", "execute"}:
                            assert key.attrib["cap-path"] in cap_paths
    assert not cg_variants
    with zipfile.ZipFile(folder / "9860-slim.e98skin") as archive:
        original = archive.read("skin.xml")
        artwork = archive.read("faceplate.svg")
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "custom.e98skin"

        def validate(
            xml: ET.Element, valid: bool, art: bytes | None = artwork, css: bytes | None = None
        ) -> None:
            with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_STORED) as archive:
                archive.writestr("skin.xml", ET.tostring(xml, encoding="utf-8"))
                if art is not None:
                    archive.writestr("faceplate.svg", art)
                if css is not None:
                    archive.writestr("style.css", css)
            result = subprocess.run(
                [executable, "--validate-skin", str(path)], capture_output=True, timeout=10
            )
            assert (result.returncode == 0) == valid, (result.returncode, result.stderr)

        # Legacy CG packages omitted the layout. Explicit layouts must match the matrix.
        for model, wrong_layout in (("fxcg50", "fx-cg100"), ("fx1augraph", "fx-9860")):
            with zipfile.ZipFile(folder / f"{model}.e98skin") as archive:
                color = ET.fromstring(archive.read("skin.xml"))
                art = archive.read("faceplate.svg")
            color.set("keyboard-layout", wrong_layout)
            validate(color, False, art)
            color.attrib.pop("keyboard-layout")
            validate(color, True, art)

        xml = ET.fromstring(original)
        xml.set("keyboard-layout", "fx-fd10")
        validate(xml, False)
        xml.attrib.pop("keyboard-layout")
        validate(xml, False)
        xml.set("keyboard-layout", "fx-9860-slim")
        lcd = xml.find("lcd")
        assert lcd is not None
        active = {k: lcd.attrib[k] for k in ("active-x", "active-y", "active-w", "active-h")}
        for k in active:
            lcd.attrib.pop(k)
        validate(xml, True)  # Existing v5 package: implicit legacy fit.
        lcd.attrib.update(active)
        validate(xml, True)
        lcd.attrib.pop("active-h")
        validate(xml, False)
        lcd.attrib.update(active)
        lcd.set("active-x", str(int(lcd.attrib["x"]) - 1))
        validate(xml, False)
        lcd.attrib.update(active)
        lcd.set("active-w", str(int(active["active-w"]) - 1))
        validate(xml, False)
        lcd.attrib.update(active)
        lcd.set("active-x", str(int(active["active-x"]) + 2))
        validate(xml, True)  # Explicit off-center raster.
        lcd.attrib.update(active)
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
        xml = ET.fromstring(original)
        xml.set("renderer", "vector")
        validate(xml, True, None)
        xml.set("renderer", "svg")
        validate(xml, False, None)
        xml.set("housing", "custom")
        xml.set("width", "420")
        for key in xml.iter("key"):
            key.set("paint", "artwork")
        prefix = b'<svg xmlns="http://www.w3.org/2000/svg" width="420" height="504" viewBox="0 0 420 504">'
        custom = (
            prefix
            + b'<rect width="420" height="504" fill="#BBAACC"/>'
            + b'<path fill="#253044" d="M 66 278 L 106 278 L 86 298 Z"/>'
            + b'<text x="76" y="287" font-size="10">F1</text></svg>'
        )
        first = next(xml.iter("key"))
        first.set("cap-path", "M 66 278 L 106 278 L 86 298 Z")
        validate(xml, True, custom)
        first.set("paint", "standard")
        validate(xml, False, custom)
        first.set("paint", "artwork")
        palette = b":root { --shell: #BBAACC; --key-ink: #253044; }"
        styled = (
            prefix
            + b'<rect width="420" height="504" style="fill:var(--shell);stroke:var(--key-ink);stroke-width:1"/></svg>'
        )
        colors = xml.find("colors")
        assert colors is not None
        colors.set("shell", "var(--shell)")
        validate(xml, True, styled, palette)
        validate(xml, False, styled)
        validate(xml, False, styled, b":root { --shell: url(file:///secret); }")
        validate(xml, False, styled, b":root { --shell:#BBAACC; --shell:#FFFFFF; }")
        colors.set("shell", "#BBAACC")
        # Standard inline SVG presentation CSS is allowed, without remote URLs.
        validate(
            xml,
            True,
            prefix + b'<rect width="420" height="504" style="fill:#BBAACC;stroke:none"/></svg>',
        )
        # Reject active content, external references, malformed dimensions,
        # recursive paint definitions and excessive geometry before Qt sees it.
        for invalid in (
            b"<script>alert(1)</script>",
            b'<image href="file:///private.png" width="40" height="40"/>',
            b'<use href="#recurse" id="recurse"/>',
            b'<rect width="10" height="10" fill="url(https://example.com/a)"/>',
            b'<rect width="10" height="10" fill="url(#missing)"/>',
            b'<rect width="10" height="10" onclick="hello()"/>',
            b'<rect width="10" height="10" style="fill:url(file:///secret)"/>',
            b'<rect width="10" height="10" style="filter:url(#bad)"/>',
            b'<rect width="1e300" height="10"/>',
            b'<path d="M 1 1 L 999999999 0"/>',
            b'<clipPath id="loop"><path clip-path="url(#loop)" d="M 0 0 L 1 1 Z"/></clipPath>',
            b'<g id="duplicate"/><g id="duplicate"/>',
            b"<g>" * 49 + b"</g>" * 49,
        ):
            validate(xml, False, prefix + invalid + b"</svg>")
        validate(xml, False, custom.replace(b'width="420"', b'width="99999"', 1))
        validate(xml, False, b'<!DOCTYPE svg [<!ENTITY x "x">]>' + custom)
        validate(xml, False, b'<?xml-stylesheet href="https://example.com/remote.css"?>' + custom)
        # A valid local gradient and clip path remain usable by third-party authors.
        validate(
            xml,
            True,
            prefix
            + b'<defs><linearGradient id="a"><stop offset="0" stop-color="#112233"/><stop offset="1" stop-color="#AABBCC"/></linearGradient><clipPath id="c"><rect width="420" height="504"/></clipPath></defs><rect width="420" height="504" clip-path="url(#c)" fill="url(#a)"/></svg>',
        )
        # Exam-lamp metadata is required only for exam skins and stays on canvas.
        with zipfile.ZipFile(folder / "graph35e.e98skin") as archive:
            exam = ET.fromstring(archive.read("skin.xml"))
            exam_svg = archive.read("faceplate.svg")
        validate(exam, True, exam_svg)
        lamp = exam.find("exam-led")
        assert lamp is not None
        lamp.set("x", "999")
        validate(exam, False, exam_svg)


if __name__ == "__main__":
    test(sys.argv[1], Path(sys.argv[2]))
    test_vector(sys.argv[1], Path(sys.argv[3]))
