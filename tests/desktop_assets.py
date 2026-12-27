"""Check the generated shell resources and the deployed Qt Help manual."""

import sqlite3
import struct
import sys
import xml.etree.ElementTree as ET
import zlib
from contextlib import closing
from pathlib import Path


def check_icon(path: Path) -> None:
    data = path.read_bytes()
    sizes = (16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 128, 256)
    assert struct.unpack_from("<HHH", data) == (0, 1, len(sizes))
    start = 6 + 16 * len(sizes)
    for index, size in enumerate(sizes):
        width, height, reserved, planes, depth, length, offset = struct.unpack_from(
            "<BBHHHII", data, 6 + 16 * index
        )
        assert (width or 256) == (height or 256) == size
        assert (reserved, planes, depth, offset) == (0, 1, 32, start)
        frame = data[offset : offset + length]
        if size == 256:
            assert frame.startswith(b"\x89PNG\r\n\x1a\n")
            assert struct.unpack_from(">II", frame, 16) == (size, size)
        else:
            assert struct.unpack_from("<IiiHH", frame) == (40, size, 2 * size, 1, 32)
            assert len(frame) == 40 + 4 * size * (size + (size + 31) // 32)
            alpha = frame[43 : 40 + 4 * size * size : 4]
            assert min(alpha) == 0 and max(alpha) == 255
        start += length
    assert start == len(data)


def check_manual(assets: Path, installed: Path) -> None:
    toc = ET.parse(assets / "manual.qhp").findall(".//toc/section")
    assert len(toc) == 8
    for section, language in zip(
        toc,
        (
            "en",
            "zh_CN",
            "macro.en",
            "macro.zh_CN",
            "basic.en",
            "basic.zh_CN",
            "python.en",
            "python.zh_CN",
        ),
        strict=True,
    ):
        md = Path(__file__).resolve().parents[1] / "docs" / "manual" / f"{language}.md"
        title = md.read_text(encoding="utf-8").splitlines()[0].removeprefix("# ")
        html = (assets / f"{language}.html").read_text(encoding="utf-8")
        assert f"<title>{title}</title>" in html and "<h1" in html
        assert section.get("title") == title
        assert section.get("ref") == f"{language}.html"
        assert "font-family" not in html
        if language.startswith("macro."):
            assert "Calc.Rom.Series" in html and "SELECT CASE" in html and "END SUB" in html
        elif "." not in language:
            assert html.count("<code>EXE</code>") == 2
        headings = [
            line[3:]
            for line in md.read_text(encoding="utf-8").splitlines()
            if line.startswith("## ")
        ]
        assert len(section) == 0
        for number in range(1, len(headings) + 1):
            assert f'id="section-{number}"' in html
    qch = assets / "manual.qch"
    assert installed.read_bytes() == qch.read_bytes()
    with closing(sqlite3.connect(qch.as_uri() + "?mode=ro", uri=True)) as db:
        assert db.execute("PRAGMA integrity_check").fetchone() == ("ok",)
        stored = db.execute("SELECT Name, Data FROM FileNameTable JOIN FileDataTable ON FileId=Id")
        pages = {name: zlib.decompress(data[4:]) for name, data in stored if name.endswith(".html")}
        for language in (
            "en",
            "zh_CN",
            "macro.en",
            "macro.zh_CN",
            "basic.en",
            "basic.zh_CN",
            "python.en",
            "python.zh_CN",
        ):
            name = f"{language}.html"
            assert pages[name] == (assets / name).read_bytes()


if __name__ == "__main__":
    source = Path(sys.argv[1]).resolve()
    check_icon(source / "emu98.ico")
    check_manual(source, Path(sys.argv[2]))
