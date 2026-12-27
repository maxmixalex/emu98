"""Regenerate the bundled TextMate palettes using Pygments 2.21.0.

This is an offline maintainer utility. Desktop builds use the committed XML.
Run from the source tree after installing the pinned Pygments wheel.
"""

import plistlib
from importlib import import_module, metadata
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION = "2.21.0"
SCHEMES = {
    "default": "Pygments",
    "dracula": "Dracula",
    "github-dark": "GitHub Dark",
    "gruvbox-dark": "Gruvbox Dark",
    "gruvbox-light": "Gruvbox Light",
    "monokai": "Monokai",
    "nord": "Nord",
    "one-dark": "One Dark",
    "solarized-dark": "Solarized Dark",
    "solarized-light": "Solarized Light",
    "xcode": "Xcode",
}
SCOPES = {
    "keyword": "Keyword",
    "constant.numeric": "Number",
    "string": "String",
    "comment": "Comment",
    "keyword.operator": "Operator",
    "variable": "Name.Variable",
    "entity.name.function": "Name.Function",
    "variable.parameter": "Name.Variable",
    "variable.other.property": "Name.Attribute",
    "entity.name.type": "Name.Class",
    "support.function": "Name.Builtin",
    "constant.language": "Keyword.Constant",
    "entity.name.namespace": "Name.Namespace",
}


def mix(base: str, text: str, fraction: float) -> str:
    rgb = bytes.fromhex(base[1:])
    rgb2 = bytes.fromhex(text[1:])
    return (
        "#"
        + bytes(round(a + fraction * (b - a)) for a, b in zip(rgb, rgb2, strict=True)).hex().upper()
    )


def theme_bytes(theme: str, title: str) -> bytes:
    styles = import_module("pygments.styles")
    tokens = import_module("pygments.token")
    style = styles.get_style_by_name(theme)
    bg = style.background_color.upper()
    # In Pygments an unspecified foreground inherits from the host document.
    fg = "#" + (style.style_for_token(tokens.Text)["color"] or "202124").upper()
    dark = sum(bytes.fromhex(bg[1:])) < sum(bytes.fromhex(fg[1:]))
    if theme == "gruvbox-light":
        fg = "#3C3836"
    # A Pygments line highlight often assumes an HTML page with no selection,
    # current-line or debugging indicators. Provide editor-specific contrasts.
    base = {
        "background": bg,
        "foreground": fg,
        "selection": mix(bg, fg, 0.32 if dark else 0.22),
        "lineHighlight": mix(bg, fg, 0.07),
        "gutter": mix(bg, fg, 0.04),
    }
    roles: list[dict[str, object]] = [{"settings": base}]
    for scope, token in SCOPES.items():
        kind = tokens
        for segment in token.split("."):
            kind = getattr(kind, segment)
        fields = style.style_for_token(kind)
        font = " ".join(key for key in ("bold", "italic", "underline") if fields[key])
        color = "#" + fields["color"].upper() if fields["color"] else fg
        roles.append({"scope": scope, "settings": {"foreground": color, "fontStyle": font}})
    for scope, color in [
        ("markup.changed.emu98.execution", "#F6B21D"),
        ("invalid.illegal", "#FF9393" if dark else "#BA2828"),
        ("markup.deleted.emu98.breakpoint", "#E54A52" if dark else "#C83232"),
    ]:
        roles.append({"scope": scope, "settings": {"foreground": color}})
    return plistlib.dumps({"name": title, "settings": roles}, sort_keys=False)


def main() -> None:
    dist = metadata.distribution("Pygments")
    if dist.version != VERSION:
        raise SystemExit(f"Expected Pygments {VERSION}, found {dist.version}")
    for index, (name, title) in enumerate(SCHEMES.items(), 4):
        path = ROOT / "data" / "editor" / f"{index:02}-{name}.e98editor"
        path.write_bytes(theme_bytes(name, title))
    credit = (
        f"Pygments {VERSION}\nhttps://pygments.org/styles/\n"
        f"https://github.com/pygments/pygments/tree/{VERSION}/pygments/styles\n\n"
        "The following editor schemes adapt syntax colors and font styles from Pygments.\n"
        "Emu98 supplies editor backgrounds for selections, the gutter and debugging.\n\n"
        + "\n".join(f"{title} ({name})" for name, title in SCHEMES.items())
        + "\n\n"
    )
    notice = next(f for f in dist.files or [] if f.name == "LICENSE")
    (ROOT / "licenses" / "Pygments.txt").write_bytes(credit.encode() + notice.read_binary())


if __name__ == "__main__":
    main()
