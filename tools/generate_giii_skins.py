"""Draw the GIII family from the photographed fascia and EN-5/FR-5 key diagrams.

Coordinates are logical faceplate pixels. The v5 hit geometry and the artwork
are emitted together. All lettering is outlined; no host font or photo is used
when building or rendering a skin. See docs/giii-development.md for sources.
"""

import argparse
import json
import xml.etree.ElementTree as ET
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

WIDTH, HEIGHT = 320, 672
KEYPAD_TOP = 240
# Photo-derived glass and active dot-matrix rectangles (absolute canvas coordinates).
# The pixel field occupies about 93% of the glass width and 81% of its height.
LCD_GLASS = (38, 70, 244, 141)
LCD_ACTIVE = (46, 83, 228, 114)
REPLAY = (212, 288, 82, 76)


class Finish(NamedTuple):
    identifier: str
    model: str
    finish: str
    shell: str
    rail: str
    print_ink: str
    soft: str
    soft_ink: str
    key: str
    key_ink: str
    number: str
    number_ink: str
    replay: str
    power: str
    power_ink: str
    execute_ink: str
    shift_ink: str
    alpha_ink: str
    french: bool = False
    entry: bool = False


# Colors are sampled visually from straight-on product photos, not calibrated
# colorimeter measurements. The dark teal models have a silver perimeter, not
# light turquoise faceplates. SHIFT/ALPHA are colored lettering on ordinary caps.
FINISHES = (
    Finish(
        "9860-giii",
        "fx-9860GIII",
        "",
        "#d6d7d4",
        "#b7bab7",
        "#45494a",
        "#d1d3d0",
        "#555a59",
        "#d6d7d4",
        "#494c4d",
        "#999c98",
        "#f7f7f4",
        "#aeb1ad",
        "#1484a7",
        "#f6fbfc",
        "#316378",
        "#9a792a",
        "#a95265",
    ),
    Finish(
        "9750-giii",
        "fx-9750GIII",
        "Default",
        "#303130",
        "#1a1c1d",
        "#c2c3c0",
        "#212222",
        "#c4c6c3",
        "#323332",
        "#d3d4d1",
        "#626460",
        "#f1f2ee",
        "#333638",
        "#93b443",
        "#f9fbea",
        "#b5d85a",
        "#b7984a",
        "#c48192",
    ),
    Finish(
        "9750-giii-white",
        "fx-9750GIII",
        "White",
        "#d6d7d4",
        "#b7bab7",
        "#454949",
        "#d2d4d2",
        "#555a59",
        "#d9dad7",
        "#464b4b",
        "#9c9e99",
        "#f7f8f5",
        "#b1b4b0",
        "#a5d34d",
        "#f9fbea",
        "#21733c",
        "#96762a",
        "#a95265",
    ),
    Finish(
        "9750-giii-pink",
        "fx-9750GIII",
        "Sakura Pink",
        "#ebcdd1",
        "#c6a2a7",
        "#555556",
        "#c8879b",
        "#fff2f5",
        "#efd5d7",
        "#535454",
        "#e4e5df",
        "#535b59",
        "#c889a0",
        "#d08fa3",
        "#fff4f6",
        "#4c6499",
        "#99742a",
        "#a7516a",
    ),
    Finish(
        "graph35e-ii",
        "Graph 35+E II",
        "",
        "#d5d6d3",
        "#13758b",
        "#414849",
        "#a0a4a1",
        "#f6f7f5",
        "#d6d8d5",
        "#494d4f",
        "#999d99",
        "#f6f8f3",
        "#aeb2af",
        "#167fa4",
        "#f7fbfc",
        "#23647e",
        "#967628",
        "#a74c63",
        True,
    ),
    Finish(
        "7400-giii",
        "fx-7400GIII",
        "",
        "#146075",
        "#b8bebd",
        "#e0e8e8",
        "#135569",
        "#e4eeee",
        "#1e657a",
        "#e0eded",
        "#206779",
        "#eaf4f3",
        "#1a5369",
        "#13546b",
        "#e5f1f3",
        "#79c1d9",
        "#d0ac5b",
        "#d293ac",
        False,
        True,
    ),
    Finish(
        "graph25e-ii",
        "Graph 25+E II",
        "",
        "#1c6478",
        "#bbc2c2",
        "#e2eaeb",
        "#245970",
        "#e0ebef",
        "#366d81",
        "#e2eced",
        "#376f82",
        "#edf5f4",
        "#21546c",
        "#21546a",
        "#e5f1f5",
        "#8cc6d9",
        "#d1b36a",
        "#d79ab2",
        True,
        True,
    ),
)


@dataclass(frozen=True)
class Legend:
    identifier: str
    label: str
    shift: str = ""
    alpha: str = ""


CONTROL = (
    Legend("SHIFT", "SHIFT"),
    Legend("OPTN", "OPTN"),
    Legend("VARS", "VARS", "PRGM"),
    Legend("MENU", "MENU", "SET UP"),
    Legend("ALPHA", "ALPHA", "A-LOCK"),
    Legend("SQUARE", "x²", "√", "r"),
    Legend("^", "^", "ˣ√", "θ"),
    Legend("EXIT", "EXIT", "QUIT"),
)
SCIENCE = (
    Legend("XTT", "X,θ,T", "∠", "A"),
    Legend("LOG", "log", "10ˣ", "B"),
    Legend("LN", "ln", "eˣ", "C"),
    Legend("SIN", "sin", "sin⁻¹", "D"),
    Legend("COS", "cos", "cos⁻¹", "E"),
    Legend("TAN", "tan", "tan⁻¹", "F"),
    Legend("FRAC", "□/□", "■□/□", "G"),
    Legend("FD", "S↔D", "a b/c↔d/c", "H"),
    Legend("(", "(", "³√", "I"),
    Legend(")", ")", "x⁻¹", "J"),
    Legend(",", ",", "↶□", "K"),
    Legend("STORE", "→", "↷□", "L"),
)
NUMERIC = (
    Legend("7", "7", "CAPTURE", "M"),
    Legend("8", "8", "CLIP", "N"),
    Legend("9", "9", "PASTE", "O"),
    Legend("DEL", "DEL", "INS", "UNDO"),
    Legend("AC/ON", "AC/ON", "OFF"),
    Legend("4", "4", "CATALOG", "P"),
    Legend("5", "5", "", "Q"),
    Legend("6", "6", "", "R"),
    Legend("*", "×", "{", "S"),
    Legend("/", "÷", "}", "T"),
    Legend("1", "1", "List", "U"),
    Legend("2", "2", "Mat", "V"),
    Legend("3", "3", "", "W"),
    Legend("+", "+", "[", "X"),
    Legend("-", "−", "]", "Y"),
    Legend("0", "0", "i", "Z"),
    Legend(".", "•", "=", "SPACE"),
    Legend("EXP", "×10ˣ", "π", "”"),
    Legend("NEG", "(−)", "Ans"),
    Legend("EXE", "EXE", "↵"),
)
SOFT = ("Trace", "Zoom", "V-Window", "Sketch", "G-Solv", "G↔T")


def legends(finish: Finish, item: Legend) -> Legend:
    """Physical silk-screen distinctions, not a guest keyboard-map change."""
    identifier, label, shift, alpha = item.identifier, item.label, item.shift, item.alpha
    if finish.french and identifier in ("SIN", "COS", "TAN"):
        shift = {"SIN": "Asn", "COS": "Acs", "TAN": "Atn"}[identifier]
    if identifier == "FD" and finish.french:
        shift = "a+b/c↔d/c"
    if finish.entry:
        if identifier == "FRAC":
            label, shift = ("a+b/c" if finish.french else "ab/c"), ""
        elif identifier == "FD":
            label = "F↔D"
        elif identifier in (",", "STORE", "2"):
            shift = ""
        elif identifier == "DEL":
            alpha = ""
    return Legend(identifier, label, shift, alpha)


def element(parent: ET.Element, tag: str, **attrs: str | int | float) -> ET.Element:
    return ET.SubElement(
        parent, tag, {key.replace("_", "-"): str(value) for key, value in attrs.items()}
    )


def tone(color: str, amount: float) -> str:
    """Mix a nominal plastic color toward white (+) or black (-)."""
    rgb = [int(color[i : i + 2], 16) for i in (1, 3, 5)]
    target = 255 if amount >= 0 else 0
    return "#" + "".join(f"{round(v + (target - v) * abs(amount)):02x}" for v in rgb)


# Finite outlines of the printed strings (not a font file or a glyph atlas).
# These were authored from Liberation Sans and DejaVu Sans on the development
# machine; the paths are retained so a build never needs either font.
class OutlinedText(NamedTuple):
    left: float
    right: float
    path: str


class Art:
    def __init__(
        self,
        name: str,
        lettering: dict[str, list[str | float]],
        width: int = WIDTH,
        height: int = HEIGHT,
    ) -> None:
        self.root = ET.Element(
            "svg",
            {
                "xmlns": "http://www.w3.org/2000/svg",
                "width": str(width),
                "height": str(height),
                "viewBox": f"0 0 {width} {height}",
            },
        )
        element(self.root, "title").text = name
        self.defs = element(self.root, "defs")
        self.lettering = lettering

    def gradient(
        self, name: str, stops: tuple[tuple[float, str], ...], horizontal: bool = False
    ) -> str:
        grad = element(
            self.defs,
            "linearGradient",
            id=name,
            x1="0",
            y1="0",
            x2="1" if horizontal else "0",
            y2="0" if horizontal else "1",
        )
        for offset, color in stops:
            element(grad, "stop", offset=offset, stop_color=color)
        return f"url(#{name})"

    def rect(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        r: float,
        fill: str,
        stroke: str = "none",
        sw: float = 0.6,
    ) -> None:
        element(
            self.root,
            "rect",
            x=x,
            y=y,
            width=w,
            height=h,
            rx=r,
            fill=fill,
            stroke=stroke,
            stroke_width=sw,
        )

    def path(self, d: str, fill: str, stroke: str = "none", sw: float = 0.6) -> None:
        element(
            self.root,
            "path",
            d=d,
            fill=fill,
            stroke=stroke,
            stroke_width=sw,
            stroke_linejoin="round",
            stroke_linecap="round",
        )

    def polygon(self, points: Sequence[tuple[float, float]], fill: str) -> None:
        element(
            self.root, "polygon", points=" ".join(f"{x:.2f},{y:.2f}" for x, y in points), fill=fill
        )

    def text(
        self,
        text: str,
        x: float,
        baseline: float,
        size: float,
        ink: str,
        align: str = "center",
        max_width: float = 300,
        bold: bool = False,
        stretch: float = 1.0,
    ) -> None:
        if not text:
            return
        values = self.lettering[("bold:" if bold else "regular:") + text]
        outline = OutlinedText(float(values[0]), float(values[1]), str(values[2]))
        sx = min(size * stretch / 1000, max_width / max(1, outline.right - outline.left))
        sy = size / 1000
        width = (outline.right - outline.left) * sx
        origin = (
            x
            - outline.left * sx
            - (width / 2 if align == "center" else width if align == "right" else 0)
        )
        element(
            self.root,
            "path",
            d=outline.path,
            fill=ink,
            transform=f"translate({origin:.4f} {baseline:.4f}) scale({sx:.7f} {-sy:.7f})",
        )

    def fraction(
        self, x: float, y: float, ink: str, mixed: bool = False, scale: float = 1.0
    ) -> None:
        # Centered textbook fraction template; the numerator is the filled slot
        # on the real primary cap. Secondary mixed-fraction has the extra slot.
        w, h = 8.0 * scale, 4.0 * scale
        left = x - w / 2 + (3.0 * scale if mixed else 0)
        if mixed:
            self.rect(x - 8 * scale, y - 3.2 * scale, 4 * scale, 4 * scale, 0, ink)
        self.rect(left, y - 6 * scale, w, h, 0, "none" if mixed else ink, ink, 0.85 * scale)
        self.path(
            f"M {left - 1.7 * scale} {y} L {left + w + 1.7 * scale} {y}", "none", ink, 0.9 * scale
        )
        self.rect(left, y + 2 * scale, w, h, 0, "none", ink, 0.85 * scale)

    def legend(
        self,
        text: str,
        x: float,
        baseline: float,
        size: float,
        ink: str,
        align: str = "left",
        max_width: float = 35,
    ) -> None:
        if text == "A-LOCK":
            self.rect(x, baseline - 6.1, 6.0, 6.0, 0.4, "none", ink, 0.6)
            self.text("A", x + 3.0, baseline - 0.8, 6.4, ink)
            self.text("-LOCK", x + 7.0, baseline, size, ink, "left", max_width - 7)
        elif text == "■□/□":
            self.fraction(x + 7.1, baseline - 2.8, ink, True, 0.68)
        elif text in ("a b/c↔d/c", "a+b/c↔d/c"):
            # Small conversion legend, the layout is printed as stacked b/c
            # and d/c, not the flattened XML spelling used for accessibility.
            self.text("a", x, baseline - 0.3, 7.5, ink, "left")
            self.text("b", x + 7.3, baseline - 4.1, 5.7, ink)
            self.text("c", x + 7.3, baseline + 1.7, 5.7, ink)
            self.path(f"M {x + 5} {baseline - 2.8} L {x + 9.6} {baseline - 2.8}", "none", ink, 0.6)
            self.text("↔", x + 14.0, baseline - 0.5, 8.0, ink)
            self.text("d", x + 20.8, baseline - 4.1, 5.7, ink)
            self.text("c", x + 20.8, baseline + 1.7, 5.7, ink)
            self.path(
                f"M {x + 18.3} {baseline - 2.8} L {x + 23.3} {baseline - 2.8}", "none", ink, 0.6
            )
        elif text in ("↶□", "↷□"):
            # The two printed copy/insert pictograms are small framed shapes.
            self.rect(x + 1.0, baseline - 4.4, 5, 4, 0.4, "none", ink, 0.65)
            self.rect(x + 7.0, baseline - 4.4, 5, 4, 0.4, "none", ink, 0.65)
            if text == "↶□":
                self.path(
                    f"M {x + 10} {baseline - 5.2} Q {x + 6} {baseline - 9} {x + 3} {baseline - 5.2} L {x + 5.5} {baseline - 5.2}",
                    "none",
                    ink,
                    0.75,
                )
            else:
                self.path(
                    f"M {x + 3} {baseline - 5.2} Q {x + 7} {baseline - 9} {x + 10} {baseline - 5.2} L {x + 7.5} {baseline - 5.2}",
                    "none",
                    ink,
                    0.75,
                )
        else:
            self.text(text, x, baseline, size, ink, align, max_width)


def shell_outline(inset: float, top: float, bottom: float) -> str:
    # The rounded, nearly parallel shell is wider than the GII's pinched waist.
    left, right = inset, WIDTH - inset
    return (
        f"M {left + 37} {top} C {left + 12} {top} {left} {top + 12} {left} {top + 38} "
        f"L {left} {bottom - 40} C {left} {bottom - 12} {left + 13} {bottom} {left + 39} {bottom} "
        f"L {right - 39} {bottom} C {right - 13} {bottom} {right} {bottom - 12} {right} {bottom - 40} "
        f"L {right} {top + 38} C {right} {top + 12} {right - 12} {top} {right - 37} {top} Z"
    )


def draw_housing(art: Art, finish: Finish, marking: str) -> None:
    shell, rail = finish.shell, finish.rail
    rim = art.gradient(
        "rim",
        (
            (0, tone(rail, -0.26)),
            (0.025, tone(rail, 0.24)),
            (0.095, rail),
            (0.5, tone(rail, 0.10)),
            (0.93, rail),
            (0.98, tone(rail, -0.06)),
            (1, tone(rail, -0.35)),
        ),
        True,
    )
    body = art.gradient(
        "fascia",
        (
            (0, tone(shell, -0.22)),
            (0.026, tone(shell, 0.27)),
            (0.10, tone(shell, 0.10)),
            (0.23, shell),
            (0.78, shell),
            (0.92, tone(shell, 0.07)),
            (0.974, tone(shell, 0.14)),
            (1, tone(shell, -0.17)),
        ),
        True,
    )
    art.path(shell_outline(0.8, 0.8, 671.2), rim, tone(rail, -0.32), 0.8)
    art.path(shell_outline(5.1, 4.7, 667.0), tone(rail, -0.14), tone(rail, 0.15), 0.6)
    art.path(shell_outline(8.4, 8.1, 662.8), body, tone(shell, -0.22), 0.7)
    # Satin highlight on the front lip, with a subtle curved shadow at bottom.
    art.path("M 13 38 Q 15 13 40 12 L 280 12 Q 305 13 307 38", "none", tone(shell, 0.20), 0.8)
    art.path(
        "M 13 630 Q 15 658 42 658 L 278 658 Q 305 658 307 630", "none", tone(shell, -0.10), 0.9
    )
    # Wide, sloping display recess molded into the fascia rather than an
    # independent black panel; upper case print sits above the window.
    recess = art.gradient(
        "lcd-recess",
        (
            (0, tone(shell, -0.22)),
            (0.14, tone(shell, -0.32)),
            (0.80, tone(shell, -0.12)),
            (1, tone(shell, 0.19)),
        ),
    )
    art.rect(28.5, 60.5, 263, 160, 8.5, recess, tone(shell, -0.12), 0.65)
    gasket = art.gradient(
        "lcd-bezel",
        (
            (0, tone(shell, -0.40)),
            (0.12, tone(shell, -0.26)),
            (0.78, tone(shell, -0.12)),
            (1, tone(shell, 0.08)),
        ),
    )
    art.rect(34.5, 66.5, 251, 148, 5.2, gasket, tone(shell, -0.27), 0.65)
    art.rect(*LCD_GLASS, 3.2, "#cbd9d9", "#7b8a88", 0.6)
    art.path("M 40 214.8 L 280 214.8", "none", tone(shell, 0.27), 0.7)
    model = finish.model.upper() if finish.french else finish.model
    art.text(
        model, 287, 38, 10.1, finish.print_ink, "right", 116, stretch=0.90 if finish.french else 1
    )
    art.text(marking, 287, 48, 9.5, finish.print_ink, "right", 130, True, 0.85)
    if finish.french:
        # The actual LED is on the top edge. Only its recessed lens is visible
        # in the frontal projection; illumination is supplied by the live UI.
        art.rect(59, 1, 10, 3.5, 1.5, "#4b3939", tone(rail, -0.25), 0.6)
        art.rect(61, 1.5, 6, 2, 0.9, "#816969")
    # F1–F6 occupy a molded transverse channel with reflective side walls.
    strip = art.gradient(
        "strip",
        (
            (0, tone(shell, -0.29)),
            (0.018, tone(shell, 0.48)),
            (0.045, tone(shell, 0.21)),
            (0.065, tone(shell, -0.16)),
            (0.94, tone(shell, -0.16)),
            (0.96, tone(shell, 0.22)),
            (0.982, tone(shell, 0.42)),
            (1, tone(shell, -0.29)),
        ),
        True,
    )
    art.rect(8.7, 240.2, 302.6, 33.1, 1.7, strip)
    art.rect(20.6, 244, 278.8, 25, 2.4, tone(shell, -0.17))
    art.path("M 9 239.8 L 311 239.8", "none", tone(shell, -0.25), 0.8)
    art.path("M 9 274 L 311 274", "none", tone(shell, 0.23), 0.95)
    art.path("M 9 275.1 L 311 275.1", "none", tone(shell, -0.12), 0.75)


def cap_path(x: int, y: int, w: int, h: int, radius: int, outer: str = "") -> str:
    """Rounded rectangle with the larger lower/outer corner on edge keys."""
    r = radius
    tl = r + 4 if outer == "tl" else r
    tr = r + 4 if outer == "tr" else r
    bl = r + 4 if outer == "bl" else r
    br = r + 4 if outer == "br" else r
    return (
        f"M {x + tl} {y} L {x + w - tr} {y} Q {x + w} {y} {x + w} {y + tr} "
        f"L {x + w} {y + h - br} Q {x + w} {y + h} {x + w - br} {y + h} L {x + bl} {y + h} "
        f"Q {x} {y + h} {x} {y + h - bl} L {x} {y + tl} Q {x} {y} {x + tl} {y} Z"
    )


def draw_key(
    art: Art,
    group: ET.Element,
    item: Legend,
    role: str,
    row: int,
    col: int,
    bounds: tuple[int, int, int, int],
    fill: str,
    ink: str,
    finish: Finish,
    outer: str = "",
) -> None:
    x, y, w, h = bounds
    # Artwork and clickable contour use the same low, closely fitted keycap.
    radius = 4 if role != "soft" else 3
    cap = cap_path(x, y, w, h, radius, outer)
    ET.SubElement(
        group,
        "key",
        {
            "id": item.identifier,
            "label": item.label,
            "role": role,
            "row": str(row),
            "column": str(col),
            "x": str(x),
            "y": str(y),
            "w": str(w),
            "h": str(h),
            "paint": "artwork",
            "shift_legend": item.shift,
            "alpha_legend": item.alpha,
            "fill": fill,
            "ink": ink,
            "cap-path": cap,
        },
    )
    # Shadow in the clearance, then top surface and rim. A shallow highlight
    # is far more faithful than the tall white slab edges of the first draft.
    socket = tone(finish.shell, -0.26)
    art.rect(x - 0.85, y - 0.6, w + 1.7, h + 1.65, radius + 0.8, socket)
    art.path(cap, tone(fill, -0.20), tone(fill, -0.32), 0.7)
    # Reuse palette gradient for a class of identical molded caps.
    grad_id = "cap-" + fill[1:]
    if art.defs.find(f"linearGradient[@id='{grad_id}']") is None:
        art.gradient(
            grad_id,
            (
                (0, tone(fill, 0.14)),
                (0.10, tone(fill, 0.05)),
                (0.68, fill),
                (0.91, tone(fill, -0.045)),
                (1, tone(fill, -0.18)),
            ),
        )
    art.path(cap_path(x + 1, y + 1, w - 2, h - 3, max(2, radius - 1), outer), f"url(#{grad_id})")
    art.path(
        f"M {x + radius + 1} {y + 1.4} L {x + w - radius - 1} {y + 1.4}",
        "none",
        tone(fill, 0.20),
        0.6,
    )
    if item.shift:
        centered = (role == "power" and item.identifier == "AC/ON") or item.identifier in (
            "NEG",
            "EXE",
            "MENU",
            "VARS",
            "EXIT",
        )
        legend_width = w - (13 if item.alpha else 0)
        art.legend(
            item.shift,
            x + w / 2 if centered else x,
            y - 3.7,
            8.5,
            finish.shift_ink,
            "center" if centered else "left",
            legend_width,
        )
    if item.alpha:
        art.text(
            item.alpha,
            x + w,
            y - 3.7,
            7.9,
            finish.alpha_ink,
            "right",
            min(w, 21 if len(item.alpha) > 1 else 10),
        )
    cx, cy = x + w / 2, y + h / 2 - 0.5
    label = item.label
    if label == "□/□":
        art.fraction(cx, cy, ink, scale=0.98)
    elif item.identifier == "^":
        art.path(f"M {cx - 6} {cy + 2.4} L {cx} {cy - 3.1} L {cx + 6} {cy + 2.4}", "none", ink, 1.3)
    elif item.identifier == ".":
        element(art.root, "circle", cx=cx, cy=cy, r=2.0, fill=ink)
    elif item.identifier == "AC/ON":
        art.text("AC", x + 7, cy + 5.1, 15.5, ink, "left", 20)
        art.text("/ON", x + 28, cy + 1.7, 8.8, ink, "left", 13)
    elif item.identifier == "EXP":
        art.text("×10", cx - 3.3, cy + 5.7, 17.5, ink, max_width=29)
        art.text("x", cx + 14, cy - 3, 9.3, ink)
    elif item.identifier == "NEG":
        art.text("(−)", cx, cy + 5.4, 19.3, ink, max_width=w - 8)
    elif label in ("ab/c", "a+b/c"):
        art.text(label, cx, cy + 4.2, 12.1, ink, max_width=w - 7, bold=True)
    else:
        size = (
            27
            if item.identifier.isdigit() and len(item.identifier) == 1
            else 22
            if item.identifier in ("+", "-", "*", "/")
            else 16.0
            if role in ("power", "execute")
            else 14.5
            if role == "soft"
            else 13.7
            if label in ("log", "ln", "sin", "cos", "tan", "x²")
            else 11.7
        )
        # The photographed numeric keys have tall, regular-weight lettering;
        # secondary/function keys are deliberately smaller, not bold labels.
        art.text(label, cx, cy + size * 0.35, size, ink, max_width=w - 6)


def draw_replay(art: Art, group: ET.Element, finish: Finish) -> None:
    x, y, w, h = REPLAY
    c = finish.replay
    frame = art.gradient(
        "rocker-frame",
        ((0, tone(c, -0.30)), (0.18, tone(c, 0.06)), (0.76, tone(c, -0.10)), (1, tone(c, 0.25))),
    )
    art.rect(x, y, w, h, 11, tone(finish.shell, -0.24), tone(finish.shell, 0.11), 0.7)
    art.rect(x + 2, y + 2, w - 4, h - 4, 9.6, frame, tone(c, -0.32), 0.75)
    art.rect(x + 6, y + 6, w - 12, h - 12, 8.5, tone(c, -0.10), tone(c, -0.28), 0.65)
    # Eight planar facets around an octagonal center: the GIII rocker looks
    # like a cut jewel rather than a disk with separate triangular arrow keys.
    outer = [
        (237, 295),
        (269, 295),
        (286, 309),
        (286, 343),
        (269, 357),
        (237, 357),
        (220, 343),
        (220, 309),
    ]
    inner = [
        (246, 309),
        (260, 309),
        (271, 319),
        (271, 333),
        (260, 343),
        (246, 343),
        (235, 333),
        (235, 319),
    ]
    shades = (-0.16, -0.05, 0.13, 0.29, 0.32, 0.14, -0.02, -0.18)
    for i, shade in enumerate(shades):
        n = (i + 1) % 8
        art.polygon([outer[i], outer[n], inner[n], inner[i]], tone(c, shade))
    art.polygon(inner, tone(c, 0.09))
    art.polygon([inner[0], inner[1], inner[2], (253, 326)], tone(c, 0.12))
    art.polygon([inner[4], inner[5], inner[6], (253, 326)], tone(c, 0.15))
    # Non-overlapping v5 hit rectangles for the four directional sectors.
    # The central stationary-looking facet is not an invented fifth key.
    for identifier, label, row, col, bounds, points in (
        (
            "UP",
            "▲",
            0,
            5,
            (230, 292, 46, 24),
            [(237, 295), (269, 295), (275, 302), (260, 316), (246, 316), (231, 302)],
        ),
        (
            "LEFT",
            "◀",
            1,
            4,
            (216, 316, 26, 22),
            [(220, 316), (235, 316), (242, 324), (242, 330), (235, 338), (220, 338)],
        ),
        (
            "RIGHT",
            "▶",
            1,
            6,
            (264, 316, 26, 22),
            [(271, 316), (286, 316), (286, 338), (271, 338), (264, 330), (264, 324)],
        ),
        (
            "DOWN",
            "▼",
            2,
            5,
            (230, 338, 46, 22),
            [(246, 338), (260, 338), (275, 350), (269, 357), (237, 357), (231, 350)],
        ),
    ):
        a, b, ww, hh = bounds
        cap = "M " + " L ".join(f"{px} {py}" for px, py in points) + " Z"
        ET.SubElement(
            group,
            "key",
            {
                "id": identifier,
                "label": label,
                "role": "replay",
                "row": str(row),
                "column": str(col),
                "x": str(a),
                "y": str(b),
                "w": str(ww),
                "h": str(hh),
                "paint": "artwork",
                "fill": c,
                "ink": finish.key_ink,
                "cap-path": cap,
            },
        )


def generate(finish: Finish, directory: Path, lettering: dict[str, list[str | float]]) -> None:
    name = finish.model if finish.finish in ("", "Default") else f"{finish.model} ({finish.finish})"
    marking = (
        "MODE EXAMEN"
        if finish.french
        else "POWER GRAPHIC"
        if finish.entry
        else "USB POWER GRAPHIC 3"
    )
    root = ET.Element(
        "skin",
        {
            "version": "5",
            "renderer": "svg",
            "name": name,
            "profile": "giii-sh4a-research",
            "model": finish.model.upper() if finish.french else finish.model,
            "generation": "GIII",
            "menu-model": finish.model,
            "finish": finish.finish,
            "housing": "custom",
            "display-marking": marking,
            "bottom-marking": "",
            "exam": str(finish.french).lower(),
            "exam-top": str(finish.french).lower(),
            "width": str(WIDTH),
            "height": str(HEIGHT),
            "keypad-top": str(KEYPAD_TOP),
        },
    )
    x, y, w, h = LCD_GLASS
    ax, ay, aw, ah = LCD_ACTIVE
    element(
        root,
        "lcd",
        x=x,
        y=y,
        w=w,
        h=h,
        active_x=ax,
        active_y=ay,
        active_w=aw,
        active_h=ah,
        on="#172321",
        off="#cbd9d9",
        frame="#778783",
    )
    if finish.french:
        element(root, "exam-led", x=59, y=1, w=10, h=4, edge=tone(finish.rail, -0.25))
    x, y, w, h = REPLAY
    element(root, "replay", x=x, y=y, w=w, h=h)
    element(
        root,
        "colors",
        shell=finish.shell,
        edge=tone(finish.rail, -0.25),
        panel=finish.shell,
        panel_ink=finish.print_ink,
        replay=finish.replay,
        shift_ink=finish.shift_ink,
        alpha_ink=finish.alpha_ink,
        lower_shift_ink=finish.shift_ink,
        lower_alpha_ink=finish.alpha_ink,
        side_rail=finish.rail,
        hood=finish.shell,
    )
    art = Art(name, lettering)
    draw_housing(art, finish, marking)
    soft = element(root, "group", rows=1, columns=6)
    for col, label in enumerate(SOFT):
        xx = round(27 + col * 45.5)
        draw_key(
            art,
            soft,
            Legend(f"F{col + 1}", f"F{col + 1}"),
            "soft",
            0,
            col,
            (xx, 246, 38, 22),
            finish.soft,
            finish.soft_ink,
            finish,
        )
        art.text(label, xx + 19, 233.4, 8.8, finish.shift_ink, max_width=42)
    control = element(root, "group", rows=3, columns=7)
    for index, item in enumerate(CONTROL):
        row, col = divmod(index, 4)
        role = (
            "shift"
            if item.identifier == "SHIFT"
            else "alpha"
            if item.identifier == "ALPHA"
            else "function"
        )
        ink = (
            finish.shift_ink
            if role == "shift"
            else finish.alpha_ink
            if role == "alpha"
            else finish.key_ink
        )
        draw_key(
            art,
            control,
            item,
            role,
            row,
            col,
            (round(28 + col * 45.5), 301 + row * 37, 38, 21),
            finish.key,
            ink,
            finish,
            "tl" if index == 0 else "",
        )
    draw_replay(art, control, finish)
    science = element(root, "group", rows=2, columns=6)
    for index, item in enumerate(SCIENCE):
        row, col = divmod(index, 6)
        draw_key(
            art,
            science,
            legends(finish, item),
            "function",
            row,
            col,
            (round(28 + col * 45.5), 376 + row * 38, 38, 21),
            finish.key,
            finish.key_ink,
            finish,
            "bl" if index == 6 else "br" if index == 11 else "",
        )
    numeric = element(root, "group", rows=4, columns=5)
    for index, item in enumerate(NUMERIC):
        row, col = divmod(index, 5)
        role = (
            "power"
            if item.identifier in ("DEL", "AC/ON")
            else "execute"
            if item.identifier == "EXE"
            else "number"
        )
        fill = finish.power if role == "power" else finish.number
        ink = (
            finish.power_ink
            if role == "power"
            else finish.execute_ink
            if role == "execute"
            else finish.number_ink
        )
        outer = {0: "tl", 4: "tr", 15: "bl", 19: "br"}.get(index, "")
        draw_key(
            art,
            numeric,
            legends(finish, item),
            role,
            row,
            col,
            (28 + 54 * col, 459 + 45 * row, 46, 29),
            fill,
            ink,
            finish,
            outer,
        )
    directory.mkdir(parents=True, exist_ok=True)
    for tree, extension in ((root, ".xml"), (art.root, ".svg")):
        ET.indent(tree, space="  ")
        ET.ElementTree(tree).write(
            directory / (finish.identifier + extension), encoding="utf-8", xml_declaration=True
        )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    lettering: dict[str, list[str | float]] = json.loads(
        Path(__file__).with_name("giii_lettering.json").read_text(encoding="utf-8")
    )
    for finish in FINISHES:
        generate(finish, args.output, lettering)


if __name__ == "__main__":
    main()
