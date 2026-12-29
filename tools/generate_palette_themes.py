"""Generate the TextMate schemes derived from Catppuccin and Rosé Pine.

Pass the upstream palette.json and lua/rose-pine/palette.lua, respectively.
The blob IDs and licenses are in licenses/{Catppuccin,RosePine}.txt.
The Lua palette is data only. Never load or execute upstream code.
"""

import argparse
import json
import plistlib
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# TextMate scope, Catppuccin color, Rosé Pine color and font style. Keep
# the palettes distinct rather than mapping both to an ANSI color table.
ROLES = (
    ("keyword", "mauve", "iris", ""),
    ("constant.numeric", "peach", "gold", ""),
    ("string", "green", "gold", ""),
    ("comment", "overlay2", "subtle", "italic"),
    ("keyword.operator", "sky", "foam", ""),
    ("variable", "text", "text", ""),
    ("entity.name.function", "blue", "rose", ""),
    ("variable.parameter", "maroon", "iris", "italic"),
    ("variable.other.property", "blue", "foam", ""),
    ("entity.name.type", "yellow", "foam", ""),
    ("support.function", "red", "love", ""),
    ("constant.language", "peach", "love", ""),
    ("entity.name.namespace", "lavender", "foam", ""),
    ("markup.changed.emu98.execution", "yellow", "gold", ""),
    ("invalid.illegal", "red", "love", "underline"),
    ("markup.deleted.emu98.breakpoint", "maroon", "love", ""),
    ("editorInlayHint.typeForeground", "subtext1", "subtle", "italic"),
)


def write_theme(name: str, filename: str, colors: dict[str, str], *, rose: bool) -> None:
    settings = {
        "background": colors["base"],
        "foreground": colors["text"],
        "selection": colors["highlight_high" if rose else "surface1"],
        "lineHighlight": colors["highlight_low" if rose else "mantle"],
        "gutter": colors["surface" if rose else "crust"],
        "editorInlayHint.typeBackground": colors["overlay" if rose else "surface0"],
    }
    roles: list[dict[str, object]] = [{"settings": settings}]
    for scope, cat_color, rose_color, style in ROLES:
        color = colors[rose_color if rose else cat_color]
        roles.append({"scope": scope, "settings": {"foreground": color, "fontStyle": style}})
    path = ROOT / "data" / "editor" / f"{filename}.e98editor"
    path.write_bytes(plistlib.dumps({"name": name, "settings": roles}, sort_keys=False))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catppuccin", type=Path)
    parser.add_argument("rose_pine", type=Path)
    args = parser.parse_args()
    palette = json.loads(args.catppuccin.read_bytes())
    for index, key in enumerate(("latte", "frappe", "macchiato", "mocha"), 15):
        flavor = palette[key]
        colors = {k: v["hex"].upper() for k, v in flavor["colors"].items()}
        write_theme("Catppuccin " + flavor["name"], f"{index}-catppuccin-{key}", colors, rose=False)
    source = args.rose_pine.read_text(encoding="utf-8")
    for index, key in enumerate(("main", "moon", "dawn"), 19):
        name = "Rosé Pine" if key == "main" else "Rosé Pine " + key.title()
        table = re.search(rf"\b{key}\s*=\s*{{([^}}]+)}}", source)
        if not table:
            raise ValueError(f"Missing palette {key}")
        colors = {k: v.upper() for k, v in re.findall(r'(\w+)\s*=\s*"(#[0-9a-fA-F]{6})"', table[1])}
        write_theme(name, f"{index}-rose-pine-{key}", colors, rose=True)


if __name__ == "__main__":
    main()
