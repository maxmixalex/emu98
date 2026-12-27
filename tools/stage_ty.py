"""Install a verified standalone Astral ty server for the desktop build."""

import hashlib
import io
import os
import shutil
import sys
import urllib.request
import zipfile
from pathlib import Path

VERSION = "1.5.0"
TARGETS = {
    "win32": (
        "https://files.pythonhosted.org/packages/b2/96/e425c6d203dca6ea6a086a9773f48468221743c4fc08618c83adc0631710/ty-1.5.0-py3-none-win_amd64.whl",
        "17498058539ef9ba5fc90259ac0e5837f31e98812ffb7c380316aa59ccdab72a",
    ),
    "linux": (
        "https://files.pythonhosted.org/packages/e9/55/3bd5e411bc3b41c457fb0c4a61e19db5223b47b2b7ce6a10273d7247fe44/ty-1.5.0-py3-none-manylinux2014_x86_64.manylinux_2_17_x86_64.whl",
        "af44fb4ec1a86f03c1689e45428886a9c1758307ef39af094f143d067534543a",
    ),
}


def stage(destination: Path, platform: str, override: Path | None = None) -> None:
    target, expected = TARGETS[platform]
    binary = "ty.exe" if platform == "win32" else "ty"
    if override is None:
        with urllib.request.urlopen(target, timeout=60) as response:
            raw = response.read()
    else:
        raw = override.read_bytes()
    if hashlib.sha256(raw).hexdigest() != expected:
        raise ValueError("Unexpected ty distribution")
    destination.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(raw)) as whl:
        with (
            whl.open(f"ty-{VERSION}.data/scripts/{binary}") as source,
            (destination / binary).open("wb") as out,
        ):
            shutil.copyfileobj(source, out)
        (destination / binary).chmod(0o755)
        (destination / "ty-LICENSE").write_bytes(
            whl.read(f"ty-{VERSION}.dist-info/licenses/LICENSE")
        )


if __name__ == "__main__":
    stage(
        Path(sys.argv[1]),
        sys.platform,
        Path(os.environ["TY_WHEEL"]) if "TY_WHEEL" in os.environ else None,
    )
