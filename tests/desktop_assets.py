"""Check the generated shell resources and the deployed Qt Help manual."""

import sqlite3
import struct
import sys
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
    for language in ("en", "zh_CN"):
        md = Path(__file__).resolve().parents[1] / "docs" / "manual" / f"{language}.md"
        title = md.read_text(encoding="utf-8").splitlines()[0].removeprefix("# ")
        html = (assets / f"{language}.html").read_text(encoding="utf-8")
        assert f"<title>{title}</title>" in html and "<h1" in html
    qch = assets / "manual.qch"
    assert installed.read_bytes() == qch.read_bytes()
    with closing(sqlite3.connect(qch.as_uri() + "?mode=ro", uri=True)) as db:
        assert db.execute("PRAGMA integrity_check").fetchone() == ("ok",)


if __name__ == "__main__":
    source = Path(sys.argv[1]).resolve()
    check_icon(source / "emu98.ico")
    check_manual(source, Path(sys.argv[2]))
