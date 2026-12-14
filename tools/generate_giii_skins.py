"""Generate original GIII SVG skins from one shared geometry and six palettes.

See docs/giii-development.md for reference photographs and qualification limits.
The generated packages contain no firmware or copied manufacturer artwork.
"""

import argparse
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class Finish:
    identifier: str
    model: str
    finish: str
    shell: str
    edge: str
    panel: str
    panel_ink: str
    soft: str
    key: str
    key_ink: str
    number: str
    number_ink: str
    replay: str
    shift: str
    alpha: str
    power: str
    accent: str
    shift_ink: str
    alpha_ink: str


# Visual estimates from published photographs, not measured color values.
FINISHES = (
    Finish(
        "9860-giii",
        "fx-9860GIII",
        "",
        "#e6e5e2",
        "#999c9f",
        "#292c30",
        "#f4f4f2",
        "#8d949b",
        "#393b40",
        "#fafaf9",
        "#e5e5e3",
        "#25272a",
        "#a2a6ab",
        "#d2a744",
        "#a94b4b",
        "#8298ab",
        "#2f6599",
        "#876117",
        "#a13240",
    ),
    Finish(
        "9750-giii",
        "fx-9750GIII",
        "Default",
        "#303236",
        "#181b1f",
        "#1f2124",
        "#f3f4f2",
        "#8c969d",
        "#45484d",
        "#f9faf8",
        "#d9dbda",
        "#25292d",
        "#777e83",
        "#abc65a",
        "#aa505a",
        "#b8ce64",
        "#b1ce63",
        "#d6e69a",
        "#efa1aa",
    ),
    Finish(
        "9750-giii-white",
        "fx-9750GIII",
        "White",
        "#f1f0eb",
        "#c2c4c2",
        "#d4d7d7",
        "#283239",
        "#94aeb7",
        "#b4b9bb",
        "#202d35",
        "#f7f6f1",
        "#30383c",
        "#a3b4ba",
        "#d2b04e",
        "#ba6a7f",
        "#7faab6",
        "#36839c",
        "#926a24",
        "#a34662",
    ),
    Finish(
        "9750-giii-pink",
        "fx-9750GIII",
        "Sakura Pink",
        "#e9bfc9",
        "#b88491",
        "#f2dce2",
        "#403b43",
        "#ca91a5",
        "#b4a5ac",
        "#28252a",
        "#f7ecef",
        "#39343b",
        "#c1a3b1",
        "#e2be62",
        "#c77b98",
        "#cf8ea6",
        "#367696",
        "#896020",
        "#97435e",
    ),
    Finish(
        "graph35e-ii",
        "Graph 35+E II",
        "",
        "#edeeeb",
        "#337c9f",
        "#d4d6d4",
        "#272b30",
        "#a8afb6",
        "#383a40",
        "#f9faf9",
        "#e2e4e1",
        "#262a2c",
        "#a1a6ae",
        "#d2ae4c",
        "#b85c58",
        "#6098b8",
        "#37658c",
        "#8e631d",
        "#a23f4c",
    ),
    Finish(
        "7400-giii",
        "fx-7400GIII",
        "",
        "#b8d9d7",
        "#568e8e",
        "#d3e2df",
        "#26383b",
        "#77aeb0",
        "#466166",
        "#f6faf9",
        "#e3eeeb",
        "#263c40",
        "#82adb0",
        "#d7b954",
        "#b66b74",
        "#65a1a2",
        "#287984",
        "#85601b",
        "#943c50",
    ),
)

# Named keys, primary, shift and alpha legends; not physical scan wiring.
CONTROL = (
    ("SHIFT", "SHIFT", "", ""),
    ("OPTN", "OPTN", "", ""),
    ("VARS", "VARS", "PRGM", ""),
    ("MENU", "MENU", "SET UP", ""),
    ("ALPHA", "ALPHA", "A-LOCK", ""),
    ("SQUARE", "x²", "√", "r"),
    ("^", "^", "ˣ√", "θ"),
    ("EXIT", "EXIT", "QUIT", ""),
)
SCIENCE = (
    ("XTT", "X,θ,T", "∠", "A"),
    ("LOG", "log", "10ˣ", "B"),
    ("LN", "ln", "eˣ", "C"),
    ("SIN", "sin", "sin⁻¹", "D"),
    ("COS", "cos", "cos⁻¹", "E"),
    ("TAN", "tan", "tan⁻¹", "F"),
    ("FRAC", "□/□", "■□/□", "G"),
    ("FD", "S↔D", "a+b/c↔d/c", "H"),
    ("(", "(", "³√", "I"),
    (")", ")", "x⁻¹", "J"),
    (",", ",", "", "K"),
    ("STORE", "→", "", "L"),
)
NUMERIC = (
    ("7", "7", "CAPTURE", "M"),
    ("8", "8", "CLIP", "N"),
    ("9", "9", "PASTE", "O"),
    ("DEL", "DEL", "INS", "UNDO"),
    ("AC/ON", "AC/ON", "OFF", ""),
    ("4", "4", "CATALOG", "P"),
    ("5", "5", "", "Q"),
    ("6", "6", "", "R"),
    ("*", "×", "{", "S"),
    ("/", "÷", "}", "T"),
    ("1", "1", "List", "U"),
    ("2", "2", "Mat", "V"),
    ("3", "3", "", "W"),
    ("+", "+", "[", "X"),
    ("-", "−", "]", "Y"),
    ("0", "0", "i", "Z"),
    (".", "•", "=", "SPACE"),
    ("EXP", "×10ˣ", "π", "”"),
    ("NEG", "(−)", "Ans", ""),
    ("EXE", "EXE", "↵", ""),
)


def element(parent: ET.Element, tag: str, **attrs: str | int | float) -> ET.Element:
    return ET.SubElement(
        parent, tag, {key.replace("_", "-"): str(value) for key, value in attrs.items()}
    )


def generate(finish: Finish, directory: Path) -> None:
    french = finish.identifier == "graph35e-ii"
    entry = finish.identifier == "7400-giii"
    name = finish.model if finish.finish in ("", "Default") else f"{finish.model} ({finish.finish})"
    marking = "MODE EXAMEN" if french else "POWER GRAPHIC" if entry else "USB POWER GRAPHIC 3"
    root = ET.Element(
        "skin",
        {
            "version": "5",
            "renderer": "svg",
            "name": name,
            "profile": "giii-sh4a-research",
            "model": finish.model,
            "generation": "GIII",
            "menu-model": finish.model,
            "finish": finish.finish,
            "housing": "custom",
            "display-marking": marking,
            "bottom-marking": "",
            "exam": str(french).lower(),
            "exam-top": "false",
            "width": "320",
            "height": "672",
            "keypad-top": "236",
        },
    )
    element(root, "lcd", x=32, y=64, w=256, h=144, on="#19251b", off="#cdd6bc", frame="#68706c")
    if french:
        element(root, "exam-led", x=258, y=5, w=16, h=4, edge=finish.edge)
    element(root, "replay", x=216, y=291, w=83, h=77)
    element(
        root,
        "colors",
        shell=finish.shell,
        edge=finish.edge,
        panel=finish.panel,
        panel_ink=finish.panel_ink,
        replay=finish.replay,
        shift_ink=finish.shift_ink,
        alpha_ink=finish.alpha_ink,
        lower_shift_ink=finish.shift_ink,
        lower_alpha_ink=finish.alpha_ink,
        side_rail=finish.edge,
        hood=finish.shell,
    )
    svg = ET.Element(
        "svg",
        {
            "xmlns": "http://www.w3.org/2000/svg",
            "width": "320",
            "height": "672",
            "viewBox": "0 0 320 672",
        },
    )
    element(svg, "title").text = name

    def rect(x: int, y: int, w: int, h: int, r: int, fill: str, stroke: str = "none") -> None:
        element(svg, "rect", x=x, y=y, width=w, height=h, rx=r, fill=fill, stroke=stroke)

    def text(
        x: int,
        y: int,
        value: str,
        size: int,
        color: str,
        anchor: str = "middle",
        weight: str = "normal",
    ) -> None:
        if value:
            element(
                svg,
                "text",
                x=x,
                y=y,
                fill=color,
                font_family="sans-serif",
                font_size=size,
                text_anchor=anchor,
                font_weight=weight,
            ).text = value

    # Original, flat vector primitives for the rectangular GIII shell and display.
    rect(2, 2, 316, 668, 18, finish.edge)
    rect(6, 5, 308, 658, 15, finish.shell)
    rect(15, 21, 290, 211, 9, finish.panel)
    rect(25, 56, 270, 160, 5, "#646a69")
    rect(30, 62, 260, 148, 2, "#aab2a4")
    rect(32, 64, 256, 144, 0, "#cdd6bc")
    text(26, 43, "CASIO", 16, finish.panel_ink, "start", "bold")
    text(294, 40, finish.model, 14, finish.panel_ink, "end", "bold")
    text(294, 52, marking, 8, finish.panel_ink, "end")
    if french:
        rect(258, 5, 16, 4, 2, "#713735", finish.edge)
    rect(15, 238, 290, 38, 6, finish.panel)
    rect(216, 291, 83, 77, 13, finish.edge)
    rect(219, 294, 77, 71, 12, finish.replay)
    rect(242, 319, 31, 22, 5, finish.edge)

    # Emit the cap and its matching hit region together.
    def key(
        group: ET.Element,
        item: tuple[str, str, str, str],
        role: str,
        row: int,
        col: int,
        x: int,
        y: int,
        w: int,
        h: int,
        fill: str,
        ink: str,
        cap: str = "",
        size: int = 12,
    ) -> None:
        identifier, label, shift, alpha = item
        node = ET.SubElement(
            group,
            "key",
            {
                "id": identifier,
                "label": label,
                "role": role,
                "row": str(row),
                "column": str(col),
                "x": str(x),
                "y": str(y),
                "w": str(w),
                "h": str(h),
                "paint": "artwork",
                "shift_legend": shift,
                "alpha_legend": alpha,
                "fill": fill,
                "ink": ink,
            },
        )
        if cap:
            node.set("cap-path", cap)
            element(svg, "path", d=cap, fill=fill, stroke=finish.edge, stroke_width=1)
        else:
            rect(x, y, w, h, 4 if h < 29 else 6, finish.edge)
            rect(x + 1, y + 1, w - 2, h - 4, 3 if h < 29 else 5, fill)
        text(x, y - 4, shift, 7 if len(shift) > 7 else 8, finish.shift_ink, "start")
        text(x + w, y - 4, alpha, 7 if len(alpha) > 2 else 8, finish.alpha_ink, "end")
        if identifier == "FRAC" and not entry:
            mid = x + w // 2
            rect(mid - 4, y + 4, 8, 6, 0, fill, ink)
            element(svg, "line", x1=mid - 7, y1=y + 12, x2=mid + 7, y2=y + 12, stroke=ink)
            rect(mid - 4, y + 14, 8, 6, 0, fill, ink)
        elif identifier in ("UP", "DOWN", "LEFT", "RIGHT"):
            cx, cy = x + w // 2, y + h // 2
            points = {
                "UP": [(cx - 5, cy + 4), (cx, cy - 4), (cx + 5, cy + 4)],
                "DOWN": [(cx - 5, cy - 4), (cx, cy + 4), (cx + 5, cy - 4)],
                "LEFT": [(cx + 4, cy - 5), (cx - 4, cy), (cx + 4, cy + 5)],
                "RIGHT": [(cx - 4, cy - 5), (cx + 4, cy), (cx - 4, cy + 5)],
            }[identifier]
            element(svg, "polygon", points=" ".join(f"{a},{b}" for a, b in points), fill=ink)
        elif identifier in ("STORE", "-", "NEG"):
            cx, cy = x + w // 2, y + h // 2
            element(svg, "line", x1=cx - 6, y1=cy, x2=cx + 6, y2=cy, stroke=ink, stroke_width=1.6)
            if identifier == "STORE":
                element(
                    svg,
                    "path",
                    d=f"M {cx + 1} {cy - 5} L {cx + 6} {cy} L {cx + 1} {cy + 5}",
                    fill="none",
                    stroke=ink,
                    stroke_width=1.6,
                )
            elif identifier == "NEG":
                text(cx - 9, cy + 4, "(", 14, ink)
                text(cx + 9, cy + 4, ")", 14, ink)
        elif identifier == "FD":
            cx, cy = x + w // 2, y + h // 2
            text(cx - 11, cy + 4, label[0], 10, ink)
            text(cx + 11, cy + 4, "D", 10, ink)
            element(
                svg,
                "path",
                d=f"M {cx - 5} {cy} L {cx + 5} {cy} M {cx - 2} {cy - 3} L {cx - 5} {cy} L {cx - 2} {cy + 3} M {cx + 2} {cy - 3} L {cx + 5} {cy} L {cx + 2} {cy + 3}",
                fill="none",
                stroke=ink,
            )
        else:
            text(
                x + w // 2,
                y + h // 2 + size // 3,
                label,
                size,
                ink,
                weight="bold" if role in ("number", "power", "execute") else "normal",
            )

    soft = element(root, "group", rows=1, columns=6)
    for col, legend in enumerate(("Trace", "Zoom", "V-Window", "Sketch", "G-Solv", "G↔T")):
        key(
            soft,
            (f"F{col + 1}", f"F{col + 1}", "", ""),
            "soft",
            0,
            col,
            22 + col * 47,
            247,
            40,
            23,
            finish.soft,
            "#ffffff",
            size=10,
        )
        text(42 + col * 47, 284, legend, 8, finish.shift_ink)
    control = element(root, "group", rows=3, columns=7)
    for index, item in enumerate(CONTROL):
        row, col = divmod(index, 4)
        role = "shift" if item[0] == "SHIFT" else "alpha" if item[0] == "ALPHA" else "function"
        fill = finish.shift if role == "shift" else finish.alpha if role == "alpha" else finish.key
        ink = "#ffffff" if role in ("shift", "alpha") else finish.key_ink
        key(
            control, item, role, row, col, 20 + col * 48, 302 + row * 40, 40, 25, fill, ink, size=10
        )
    for identifier, label, row, col, x, y, w, h, cap in (
        ("UP", "▲", 0, 5, 240, 294, 35, 25, "M 240 315 L 257 295 L 274 315 L 274 318 L 240 318 Z"),
        ("LEFT", "◀", 1, 4, 217, 319, 24, 23, "M 240 319 L 240 341 L 218 330 Z"),
        ("RIGHT", "▶", 1, 6, 275, 319, 24, 23, "M 275 319 L 298 330 L 275 341 Z"),
        (
            "DOWN",
            "▼",
            2,
            5,
            240,
            342,
            35,
            25,
            "M 240 342 L 274 342 L 274 345 L 257 366 L 240 345 Z",
        ),
    ):
        key(
            control,
            (identifier, label, "", ""),
            "replay",
            row,
            col,
            x,
            y,
            w,
            h,
            finish.replay,
            "#30373b",
            cap,
            size=11,
        )
    science = element(root, "group", rows=2, columns=6)
    for index, (identifier, label, shift, alpha) in enumerate(SCIENCE):
        if french and identifier in ("SIN", "COS", "TAN"):
            shift = {"SIN": "Asn", "COS": "Acs", "TAN": "Atn"}[identifier]
        if entry and identifier in ("FRAC", "FD"):
            label = "a b/c" if identifier == "FRAC" else "F↔D"
        row, col = divmod(index, 6)
        key(
            science,
            (identifier, label, shift, alpha),
            "function",
            row,
            col,
            21 + col * 47,
            384 + row * 40,
            40,
            25,
            finish.key,
            finish.key_ink,
            size=11,
        )
    numeric = element(root, "group", rows=4, columns=5)
    for index, (identifier, label, shift, alpha) in enumerate(NUMERIC):
        if entry and identifier == "DEL":
            alpha = ""
        row, col = divmod(index, 5)
        role = (
            "power"
            if identifier in ("DEL", "AC/ON")
            else "execute"
            if identifier == "EXE"
            else "number"
        )
        fill = finish.power if role == "power" else finish.number
        ink = (
            "#202b30"
            if role == "power"
            else finish.accent
            if role == "execute"
            else finish.number_ink
        )
        key(
            numeric,
            (identifier, label, shift, alpha),
            role,
            row,
            col,
            22 + col * 57,
            466 + row * 45,
            49,
            34,
            fill,
            ink,
            size=12 if len(label) > 2 else 18,
        )
    directory.mkdir(parents=True, exist_ok=True)
    for tree, extension in ((root, ".xml"), (svg, ".svg")):
        ET.indent(tree, space="  ")
        ET.ElementTree(tree).write(
            directory / (finish.identifier + extension), encoding="utf-8", xml_declaration=True
        )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    for finish in FINISHES:
        generate(finish, args.output)


if __name__ == "__main__":
    main()
