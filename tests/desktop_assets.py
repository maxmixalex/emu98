"""Check the generated shell resources and the deployed Qt Help manual."""

import ast
import json
import re
import sqlite3
import struct
import sys
import xml.etree.ElementTree as ET
import zlib
from contextlib import closing
from html import unescape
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


def check_topic(source: Path, assets: Path, section: ET.Element, locale: str) -> set[str]:
    name = section.attrib["ref"]
    md = (source / name).with_suffix(".md").read_text(encoding="utf-8")
    title = md.splitlines()[0].removeprefix("# ")
    html = (assets / name).read_text(encoding="utf-8")
    assert section.get("title") == title
    assert f"<title>{title}</title>" in html and html.count("<h1 ") == 1
    assert "font-family" not in html
    headings = re.findall(r"^##? ", md, re.MULTILINE)
    assert re.findall(r'id="section-(\d+)"', html) == [str(i) for i in range(len(headings))]

    # Internal links must survive Markdown conversion, including those in tables.
    if name == f"{locale}.html":
        md = md.replace("MicroPython", f"[MicroPython](python.{locale}.md)")
    assert html.count("<kbd>") == md.count("[[key:") and "[[key:" not in html, name
    models = re.findall(r"\[\[model:([^\]]+)\]\]", md)
    assert re.findall(r'<span class="model">([^<]+)</span>', html) == models, name
    assert "[[model:" not in html, name
    if name.startswith("python-versions."):
        assert models == ["fx-9750GIII", "fx-9860GIII", "Graph 35+E II"]
    if name == "python-02-lexical.zh_CN.html":
        assert 'class="toc-entry"' not in html and "•" in html
    links = re.findall(r'href="([^"#][^"]*)"', html)
    assert links == [
        f"{stem}.html{fragment}"
        for stem, fragment in re.findall(r"\]\(([^)]+)\.md(#[\w.-]+)?\)", md)
    ], name
    notes = re.findall(r"^\[\^(\d+)\]:", md, re.MULTILINE)
    assert re.findall(r'name="fn-(\d+)"', html) == notes
    assert re.findall(r'<sup><a name="fnref-(\d+)"', html) == notes
    assert re.findall(r'href="#fn-(\d+)"', html) == notes
    assert re.findall(r'href="#fnref-(\d+)"', html) == notes
    assert html.count('class="admonition" width') == md.count("> [!")
    assert not re.search(r"[\ue000-\ue003]", html)
    for link in links:
        target, _, anchor = link.partition("#")
        if anchor:
            assert (assets / target).read_text(encoding="utf-8").count(f'name="{anchor}"') == 1, (
                link
            )
        assert Path(target).name == target and target.endswith(f".{locale}.html")
        assert (assets / target).is_file() and (source / target).with_suffix(".md").is_file()
    if "| --- |" in md:
        assert "<table " in html and "<th " in html and "<td>" in html
    if notes:
        assert html.count('class="footnote"') == len(notes)
        assert 'class="notes"' in html
        if locale == "zh_CN":
            assert "<strong>备注</strong>" in html
    if name.startswith("python-numeric."):
        assert f'<a href="python-13-math.{locale}.html"><code>math</code></a>' in html
    if name.startswith("python"):
        web_ids = re.findall(r'<a id="((?:api|section)-[\w.]+)"></a>', md)
        qt_ids = re.findall(r'name="((?:api|section)-[\w.]+)"', html)
        assert web_ids == qt_ids, name
        assert 'class="related"' not in html and "»" not in md, name
        assert not re.search(r"\[(?:Previous|Next|上一页|下一页)\]\(", md), name
        assert "<footer" not in html and "<script" not in html
        assert "—" not in md and "–" not in md
        assert html.count('<div class="highlight-python">') == md.count("```python")
        if name == f"python.{locale}.html":
            assert links[0] == f"python-tutorial.{locale}.html"
            assert 'class="toc-child"' not in html
            assert 'class="note"' in html and "GIII" in html
            assert html.count('class="part"') == 8
        if name == f"python-interpreter.{locale}.html":
            term = "交互模式" if locale == "zh_CN" else "interactive mode"
            assert f"<em>{term}</em>" in html
        if name == f"python-arithmetic.{locale}.html":
            assert notes == ["1", "2"]
        if name == f"python-decisions.{locale}.html":
            assert (
                f'<a href="python-07-flow.{locale}.html#section-2"><code>while</code></a>' in html
            )
        if name.startswith("python-14-plot"):
            assert html.count('<dl class="py function">') == 5
    if name == f"{locale}.html":
        assert html.count("<code>EXE</code>") == 2

    # Escaping must preserve indentation, line breaks and literal operators.
    examples = re.findall(r"^```(\w+)\n(.*?)\n```", md, re.MULTILINE | re.DOTALL)
    if name.startswith("python"):
        assert html.count('<div class="highlight-pycon">') == sum(
            language == "pycon" or code.startswith(">>> ") for language, code in examples
        ), name
    rendered = re.findall(r"<pre>(.*?)</pre>", html, re.DOTALL)
    assert [code for _, code in examples] == [unescape(text) for text in rendered], name
    if name.startswith(("lua", "basic")):
        kind = name.split("-")[0].split(".")[0]
        assert html.count(f'<div class="highlight-{kind}">') == md.count(f"```{kind}")
    for language, code in examples:
        if language == "python":
            ast.parse(code, filename=name)
    return {link.partition("#")[0] for link in links}


def check_python_topics(assets: Path, children: list[str], locale: str) -> None:
    assert children[0] == f"python-tutorial.{locale}.html"
    for obsolete in ("contents", "index", "modules", "search"):
        assert f"python-{obsolete}.{locale}.html" not in children
    entries = [
        anchor
        for name in children
        for anchor in re.findall(
            r'name="api-([\w.]+)"', (assets / name).read_text(encoding="utf-8")
        )
    ]
    symbols = set(entries)
    assert len(symbols) == len(entries)
    assert {"slice", "tuple.index", "bytes.split", "turtle.fd", "math.pi"} <= symbols


def check_manual(assets: Path, installed: Path) -> None:
    source = Path(__file__).resolve().parents[1] / "docs" / "manual"
    expected = {p.with_suffix(".html").name for p in source.glob("*.md")}
    manual = ET.parse(assets / "manual.qhp")
    images = {p.relative_to(source).as_posix() for p in (source / "images").glob("*.png")}
    files = expected | images | {"manual.toc", "manual.en.json", "manual.zh_CN.json"}
    for locale in ("en", "zh_CN"):
        catalog = json.loads((assets / f"manual.{locale}.json").read_bytes())
        assert set(catalog) == {name for name in expected if name.endswith(f"{locale}.html")}
        for name, sections in catalog.items():
            html = (assets / name).read_text(encoding="utf-8")
            assert len(sections) == html.count('id="section-'), name
            assert all(section["blocks"][0] for section in sections), name
        assert any(
            section["terms"].get("math.sqrt") == "api"
            for section in catalog[f"python-13-math.{locale}.html"]
        )
    assert {e.text for e in manual.findall(".//files/file")} == files
    referenced = set()
    for name in expected:
        refs = re.findall(
            r'<img src="(images/[^"]+)" alt="[^"]+"', (assets / name).read_text(encoding="utf-8")
        )
        assert all(ref.endswith(f".{name.split('.')[-2]}.png") for ref in refs), name
        referenced.update(refs)
    assert referenced == images and len(images) >= 6
    for name in images:
        png = (assets / name).read_bytes()
        assert png == (source / name).read_bytes()
        width, height = struct.unpack_from(">II", png, 16)
        assert width >= 960 and height >= 600, name
    toc = ET.parse(assets / "manual.toc").getroot()
    project_toc = manual.find(".//toc")
    assert project_toc is not None and ET.tostring(toc) == ET.tostring(project_toc)
    languages = list(toc)
    assert len(languages) == 2
    for left, right in zip(languages[0].iter(), languages[1].iter(), strict=True):
        assert left.attrib["ref"].replace("en.html", "zh_CN.html") == right.attrib["ref"]
    # The native browser keeps history by section number when the language changes.
    for name in sorted(expected):
        if name.endswith(".en.html"):
            en = (assets / name).read_text(encoding="utf-8")
            zh = (assets / name.replace(".en.html", ".zh_CN.html")).read_text(encoding="utf-8")
            assert en.count('id="section-') == zh.count('id="section-'), name
            if name.startswith(("lua", "basic")):
                programs = r'<div class="highlight-(?:lua|basic)">.*?<pre>(.*?)</pre>'
                assert re.findall(programs, en, re.DOTALL) == re.findall(programs, zh, re.DOTALL), (
                    name
                )
            if name.startswith("python"):
                signatures = r'<dt class="sig sig-object py">(.+?)</dt>'
                assert re.findall(signatures, en) == re.findall(signatures, zh), name
                # The same example can be opened in the editor from either translation.
                programs = r'<div class="highlight-python">.*?<pre>(.*?)</pre>'
                assert re.findall(programs, en, re.DOTALL) == re.findall(programs, zh, re.DOTALL), (
                    name
                )

    seen: set[str] = set()
    for home, locale in zip(manual.findall(".//toc/section"), ("en", "zh_CN"), strict=True):
        assert home.get("ref") == f"{locale}.html"
        for section in home.iter("section"):
            assert section.attrib["ref"] not in seen
            seen.add(section.attrib["ref"])
            links = check_topic(source, assets, section, locale)
            assert all(child.attrib["ref"] in links for child in section)
        for group, stem in zip(home, ("lua", "basic", "python"), strict=True):
            root = f"{stem}.{locale}.html"
            assert group.get("ref") == root
            children = sorted(
                p.with_suffix(".html").name for p in source.glob(f"{stem}-*.{locale}.md")
            )
            assert len(children) >= 7
            refs = [item.attrib["ref"] for item in group.iter("section") if item is not group]
            assert sorted(refs) == children
            if stem == "python":
                check_python_topics(assets, refs, locale)
                top = {item.attrib["ref"].split(".", 1)[0]: item for item in group}
                assert list(top) == [
                    f"python-{name}"
                    for name in (
                        "tutorial",
                        "using",
                        "language",
                        "builtins",
                        "library",
                        "howto",
                        "faq",
                        "glossary",
                    )
                ]
                for branch in ("tutorial", "builtins", "language", "using", "howto", "faq"):
                    assert len(top[f"python-{branch}"]) >= 3
                tutorial = top["python-tutorial"]
                assert len(tutorial) >= 16
                for number, lesson in enumerate(tutorial, 1):
                    assert lesson.attrib["title"].startswith(f"{number}. ")
                    page = lesson.attrib["ref"]
                    chapter = (assets / page).read_text(encoding="utf-8")
                    contents = (assets / tutorial.attrib["ref"]).read_text(encoding="utf-8")
                    for i in range(1, chapter.count('id="section-')):
                        assert f'href="{page}#section-{i}"' in contents
                assert 'class="toc-child"' in contents
                for branch in ("16-types", "versions"):
                    assert (
                        top["python-using"].find(f"section[@ref='python-{branch}.{locale}.html']")
                        is not None
                    )
                library = top["python-library"]
                assert (
                    top["python-builtins"].find(f"section[@ref='python-11-builtins.{locale}.html']")
                    is not None
                )
                assert (
                    library.find(f"section/section[@ref='python-14-plot.{locale}.html']")
                    is not None
                )
            else:
                parts = (
                    ("tutorial", "using", "howto", "library", "state", "runtime", "54")
                    if stem == "lua"
                    else ("tutorial", "using", "language", "library", "howto", "faq")
                )
                assert [item.attrib["ref"] for item in group] == [
                    f"{stem}-{part}.{locale}.html" for part in parts
                ]
                landing = (assets / root).read_text(encoding="utf-8")
                assert landing.count('class="part"') == len(parts)
                for part in group:
                    assert len(part) >= 2
                    body = (assets / part.attrib["ref"]).read_text(encoding="utf-8")
                    assert [item.attrib["ref"] for item in part] == re.findall(
                        r'<p class="toc-entry"><a href="([^"#]+)"', body
                    )
                    assert 'class="toc-child"' in body
                for child in children:
                    body = (assets / child).read_text(encoding="utf-8")
                    assert "‹" not in body and "›" not in body
    assert seen == expected

    qch = assets / "manual.qch"
    assert installed.read_bytes() == qch.read_bytes()
    with closing(sqlite3.connect(qch.as_uri() + "?mode=ro", uri=True)) as db:
        assert db.execute("PRAGMA integrity_check").fetchone() == ("ok",)
        stored = db.execute("SELECT Name, Data FROM FileNameTable JOIN FileDataTable ON FileId=Id")
        pages = {
            name: zlib.decompress(data[4:])
            for name, data in stored
            if name.endswith((".html", ".toc", ".png", ".json"))
        }
        assert set(pages) == files
        for name, content in pages.items():
            assert content == (assets / name).read_bytes()


if __name__ == "__main__":
    source = Path(sys.argv[1]).resolve()
    check_icon(source / "emu98.ico")
    check_manual(source, Path(sys.argv[2]))
