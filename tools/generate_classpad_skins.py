# SPDX-License-Identifier: GPL-3.0-only
"""ClassPad II v5 faceplates. Artwork and key targets share the same geometry."""

import argparse
import json
import math
import xml.etree.ElementTree as ET
from pathlib import Path

from generate_giii_skins import Art, element

WIDTH, HEIGHT = 448, 1056
REPLAY = (158, 716, 132, 72)
MODELS = {"fx-cp400": "fx-CP400", "fx-cg500": "fx-CG500", "fx-cp400+e": "fx-CP400+E"}


def housing(a: Art, model: str, top: int) -> None:
    light = model == "fx-cg500"
    rail = a.gradient(
        "rail",
        (
            (0, "#abaeb4"),
            (0.035, "#f9f9fb"),
            (0.18, "#d3d5dc"),
            (0.55, "#ececef"),
            (0.91, "#d3d4da"),
            (0.977, "#fafafc"),
            (1, "#9b9fa9"),
        ),
        True,
    )
    edge = a.gradient(
        "trim",
        ((0, "#74b6e3"), (0.13, "#0c6baf"), (0.6, "#3692cf"), (0.98, "#0070c5"), (1, "#b1dbff")),
    )
    shell = a.gradient(
        "face",
        ((0, "#e3e4e7"), (0.42, "#f6f6f5"), (1, "#d6d8dc"))
        if light
        else ((0, "#292b31"), (0.27, "#15161c"), (0.75, "#21232b"), (1, "#191a1f")),
    )
    a.path(
        "M 75 2 H 373 Q 409 2 442 29 Q 447 124 446 524 L 443 1023 Q 416 1053 374 1054 H 74 Q 32 1053 5 1023 L 2 524 Q 1 124 6 29 Q 39 2 75 2 Z",
        rail,
        "#a6aab3",
        1.4,
    )
    a.rect(12, 17, 424, 1022, 68, "#aeb3bc")
    a.rect(14, 19, 420, 1018, 66, edge)
    a.rect(18, 24, 412, 1008, 62, shell, "#f6f6f7" if light else "#0d1017", 1.6)
    # The narrow exposed areas carry a diagonal two-over-two weave.
    if not light:
        for shade, offset in (("#313239", 0), ("#121317", 4)):
            tiles = []
            for y in range(26, 1026, 8):
                for x in range(21 + (y // 8 % 2) * 4 + offset, 421, 8):
                    if 45 < x < 392 and (70 < y < 673 or 709 < y < 783):
                        continue
                    if (
                        math.hypot(max(0, abs(x + 4 - 224) - 143), max(0, abs(y + 4 - 528) - 441))
                        > 59
                    ):
                        continue
                    tiles.append(f"M{x} {y}l4 4v4l-4 -4z")
            for i in range(0, len(tiles), 450):
                element(a.root, "path", fill=shade, opacity=".46", d="".join(tiles[i : i + 450]))
    label = MODELS[model]
    if light:
        a.text(label, 349, 55, 15, "#444957", max_width=82, stretch=1.14)
    elif model == "fx-cp400+e":
        a.text("MODE EXAMEN", 224, 701, 17, "#e4e5eb", bold=True)
        a.text(label, 224, 1019, 14, "#f1f1f3", stretch=1.15)
    else:
        a.text(label, 224, 701, 15, "#b5b5bd", stretch=1.18)
    surround = "#bbc0c5" if light else "#07070b"
    a.rect(47, top - 18, 354, 612, 13, "#fdfdfc" if light else "#32343c")
    a.rect(48, top - 17, 352, 609, 12, surround)
    a.rect(53, top - 10, 342, 592, 6, "#6c6f76" if light else "#18161e")
    a.rect(60, top - 4, 328, 584, 2, "#33333a" if light else "#09090c")


def icons(a: Art, top: int, light: bool) -> None:
    y = top + 528
    ink = "#fffefe"
    a.rect(64, y, 320, 48, 0, "#43444a" if light else "#24212b")
    for i, label in enumerate(("Settings", "Menu", "Main", "Resize", "Swap", "Rotate", "Esc")):
        x = round(64 + (i + 0.5) * 320 / 7)
        a.text(label, x, y + 13, 12, ink, max_width=43)
        cy = y + 30

        def line(d: str, w: float = 2.2) -> None:
            a.path(d, "none", ink, w)

        if i == 0:
            element(a.root, "circle", cx=x, cy=cy, r=6.7, fill="none", stroke=ink, stroke_width=3.4)
            for j in range(8):
                u, v = math.cos(j * math.pi / 4), math.sin(j * math.pi / 4)
                line(f"M{x + 8 * u:.2f} {cy + 8 * v:.2f}l{2 * u:.2f} {2 * v:.2f}", 3.2)
        elif i == 1:
            for dx in (-12, 1):
                for dy in (-10, 1):
                    a.rect(
                        x + dx, cy + dy, 10, 8, 0.5, ink if dx > 0 and dy > 0 else "none", ink, 1.8
                    )
        elif i == 2:
            line(f"M{x - 13} {cy + 1}h4l4 8l5 -18h13")
            line(f"M{x + 2} {cy}l9 9m-9 0l9 -9", 1.8)
        elif i == 3:
            a.rect(x - 11, cy - 10, 22, 19, 0, "none", ink, 2)
            line(f"M{x - 11} {cy - 4}h22m-11 -4v15m-3 -4l3 4l3 -4", 1.7)
        elif i == 4:
            line(
                f"M{x - 11} {cy - 1}v-9h22v7h-16m3 -3l-3 3l3 3m19 1v8h-22v-6h16m-3 -3l3 3l-3 3", 1.8
            )
        elif i == 5:
            a.rect(x - 11, cy - 10, 9, 16, 0, "none", ink, 1.8)
            a.rect(x - 4, cy, 17, 10, 0, ink)
            line(f"M{x + 2} {cy - 10}q7 0 7 6l-3 -3m3 3l3 -3")
        else:
            line(f"M{x - 10} {cy - 4}h13q12 0 8 9q-2 4 -8 4h-9m1 -18l-5 5l5 5", 2.9)


def keypad(a: Art, root: ET.Element, light: bool) -> None:
    ink = "#474959" if light else "#f4f4f8"
    blue = "#2276b1" if light else "#5aaff5"
    rim = "#7b7f8c" if light else "#08090e"
    pad = a.gradient(
        "pad", ((0, "#c6c8ce"), (0.95, "#ebebec")) if light else ((0, "#111218"), (1, "#07070a"))
    )
    a.rect(43, 712, 362, 80, 10, pad, "#868992" if light else "#303038", 1.6)
    a.gradient(
        "function",
        ((0, "#fbfbfc"), (0.15, "#dedee3"), (0.82, "#ececee"), (1, "#bec1c9"))
        if light
        else ((0, "#555760"), (0.12, "#383a44"), (0.85, "#282935"), (1, "#181a22")),
    )
    a.gradient("number", ((0, "#ffffff"), (0.16, "#f6f6f5"), (0.87, "#fdfcfa"), (1, "#d0d0d5")))
    a.gradient("execute", ((0, "#8296fb"), (0.2, "#3957d9"), (0.85, "#2944be"), (1, "#192f8a")))
    a.gradient(
        "control",
        ((0, "#eff0f3"), (0.18, "#dadce2"), (0.89, "#c8cbd2"), (1, "#acafb7"))
        if light
        else ((0, "#43444c"), (0.23, "#222329"), (0.85, "#15161b"), (1, "#101114")),
    )
    group = element(root, "group", rows=2, columns=4)

    def key(
        name: str,
        label: str,
        role: str,
        row: int,
        col: int,
        x: int,
        y: int,
        w: int,
        h: int,
        fg: str,
        fill: str,
    ) -> None:
        element(
            group,
            "key",
            id=name,
            label=label,
            role=role,
            row=row,
            column=col,
            x=x,
            y=y,
            w=w,
            h=h,
            fill=fill,
            ink=fg,
            paint="artwork",
        )

    def cap(cx: int, cy: int, w: int, h: int, style: str) -> None:
        x, y = cx - w / 2, cy - h / 2
        a.rect(x - 2, y - 1, w + 4, h + 5, 6, rim)
        a.rect(x - 1, y - 1, w + 2, h + 3, 5, "#888b98" if light else "#030406")
        a.rect(x, y, w, h, 4.5, f"url(#{style})")
        a.rect(x + 2, y + 1, w - 4, 1, 0.4, "#ffffff" if light or style == "number" else "#51525a")

    for i, (name, cx, cy, label) in enumerate(
        (
            ("KEYBOARD", 95, 733, "Keyboard"),
            ("DEL", 353, 733, "←"),
            ("SHIFT", 95, 771, "Shift"),
            ("CLEAR", 353, 771, "Clear"),
        )
    ):
        fg = blue if name == "SHIFT" else ink
        key(
            name,
            label,
            "shift" if i == 2 else "power" if i == 3 else "function",
            i // 2,
            3 * (i % 2),
            cx - 40,
            cy - 12,
            80,
            24,
            fg,
            rim,
        )
        cap(cx, cy, 78, 22, "control")
        if i == 1:
            a.path("M340 733l10 -6v4h14v4h-14v4z", fg)
        else:
            a.text(
                label,
                cx + (10 if i == 3 else 0),
                cy + 5,
                14 if i != 2 else 16,
                fg,
                bold=True,
                max_width=64,
                stretch=1.09,
            )
            if i == 3:
                a.path(
                    "M328 766 C320 771 327 781 334 776 Q339 771 333 766 M330.5 763v8",
                    "none",
                    blue,
                    2.2,
                )
    a.path(
        "M171 716 H277 Q300 752 277 788 H171 Q148 752 171 716Z",
        "url(#control)",
        "#858899" if light else "#ecebf3",
        4,
    )
    a.rect(189, 748, 70, 9, 3, "#aaaab1" if light else "#040509")
    a.rect(190, 748, 68, 6, 2, "#f0eff6")
    for i, (name, x, y, w, h, arrow) in enumerate(
        (
            ("LEFT", 158, 716, 30, 72, "M168 752l6 -5v10Z"),
            ("UP", 188, 716, 72, 36, "M224 726l5 6h-10Z"),
            ("DOWN", 188, 752, 72, 36, "M224 779l5 -6h-10Z"),
            ("RIGHT", 260, 716, 30, 72, "M280 752l-6 -5v10Z"),
        )
    ):
        key(name, name, "replay", i // 2, 1 + i % 2, x, y, w, h, ink, rim)
        a.path(arrow, "#9395a2" if light else "#08090f", "#a6a8b1" if light else "#56585f", 0.75)
    for row, names in enumerate(
        (
            ("=", "x", "y", "z", "^", "/"),
            ("(", "7", "8", "9", "*"),
            (")", "4", "5", "6", "-"),
            (",", "1", "2", "3", "+"),
            ("NEG", "0", ".", "EXP", "EXE"),
        )
    ):
        if row == 0:
            group = element(root, "group", rows=1, columns=6)
        if row == 1:
            group = element(root, "group", rows=4, columns=5)
        for col, name in enumerate(names):
            cx = (69, 131, 193, 255, 317, 379)[col] if row == 0 else (69, 142, 224, 306, 379)[col]
            cy = 816 + row * 43
            number = bool(row and 0 < col < 4)
            width = 68 if number else 46
            style = "execute" if name == "EXE" else "number" if number else "function"
            fg = (
                ("#393b4c" if light else "#17171a")
                if number
                else "#ffffff"
                if name == "EXE"
                else ink
            )
            label = {"/": "÷", "*": "×", "-": "−", "NEG": "(−)"}.get(name, name)
            key(
                name,
                label,
                style,
                max(row - 1, 0),
                col,
                cx - width // 2 - 1,
                cy - 14,
                width + 2,
                29,
                fg,
                "#3859d6" if name == "EXE" else "#ffffff" if number else rim,
            )
            cap(cx, cy, width, 26, style)
            symbols = {
                "=": "m-10 -4h20m-20 8h20",
                "^": "m-11 5l11 -11l11 11",
                "/": "m-11 0h22m-12 -7h2m-2 14h2",
                "*": "m-8 -8l16 16m-16 0l16 -16",
                "-": "m-10 0h20",
                "+": "m-10 0h20m-10 -9v18",
            }
            if name in symbols:
                a.path(f"M{cx} {cy}" + symbols[name], "none", fg, 2.55)
            elif name == "." or name == ",":
                element(a.root, "circle", cx=cx, cy=cy + 2, r=2.8, fill=fg)
                if name == ",":
                    a.path(f"M{cx + 2} {cy + 2}q1 5 -5 8", "none", fg, 1.9)
            elif name in ("EXP", "EXE"):
                a.text(label, cx, cy + 6, 16, fg, bold=True, stretch=1.09, max_width=width - 10)
            elif name in ("(", ")", "NEG"):
                a.text(label, cx, cy + 5, 21, fg, stretch=1.1)
            else:
                a.text(
                    label, cx, cy + (7 if name.isdigit() else 5), 21, fg, bold=True, stretch=1.18
                )


def generate(directory: Path, model: str, lettering: dict[str, list[str | float]]) -> None:
    light = model == "fx-cg500"
    name = MODELS[model]
    top = 84 if light else 92
    a = Art(name, lettering, WIDTH, HEIGHT)
    root = ET.Element(
        "skin",
        {
            "version": "5",
            "renderer": "svg",
            "generation": "ClassPad II",
            "profile": model,
            "name": name,
            "model": name,
            "menu-model": name,
            "housing": "custom",
            "width": str(WIDTH),
            "height": str(HEIGHT),
            "keypad-top": "710",
            "exam": "false",
            "exam-top": "false",
        },
    )
    element(
        root,
        "lcd",
        x=60,
        y=top - 4,
        w=328,
        h=584,
        active_x=64,
        active_y=top,
        active_w=320,
        active_h=528,
        on="#000000",
        off="#ffffff",
        frame="#25252b",
    )
    element(root, "replay", **dict(zip(("x", "y", "w", "h"), REPLAY, strict=True)))
    element(
        root,
        "colors",
        shell="#d8d9df",
        edge="#3184c1",
        panel="#e7e7ea" if light else "#202128",
        panel_ink="#55586a" if light else "#f5f6f7",
        replay="#ababba",
        shift_ink="#3299dd",
        alpha_ink="#333333",
        lower_shift_ink="#3299dd",
        lower_alpha_ink="#333333",
        side_rail="#d8dbe0",
    )
    housing(a, model, top)
    icons(a, top, light)
    keypad(a, root, light)
    for ext, tree in (("xml", root), ("svg", a.root)):
        ET.indent(tree)
        ET.ElementTree(tree).write(
            directory / f"{model}.{ext}", encoding="utf-8", xml_declaration=True
        )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    directory: Path = parser.parse_args().destination
    directory.mkdir(parents=True, exist_ok=True)
    lettering = json.loads(
        Path(__file__).with_name("classpad_lettering.json").read_text(encoding="utf-8")
    )
    lettering["bold:MODE EXAMEN"] = json.loads(
        Path(__file__).with_name("giii_lettering.json").read_text(encoding="utf-8")
    )["bold:MODE EXAMEN"]
    for model in MODELS:
        generate(directory, model, lettering)


if __name__ == "__main__":
    main()
