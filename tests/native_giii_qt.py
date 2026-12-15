"""Exercise the GIII desktop and file dialogs with a fresh output directory per run."""

import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path


def run(qt: Path, rom: Path) -> None:
    before = hashlib.sha256(rom.read_bytes()).digest()
    for option, captures in (
        ("--self-test-giii", ("diagnostic", "menu", "calculation", "split")),
        ("--self-test-giii-storage", ("storage",)),
    ):
        with tempfile.TemporaryDirectory(prefix="emu98-giii-qt-") as output:
            subprocess.run([qt, option, rom, output], check=True, timeout=300)
            for name in captures:
                assert (Path(output) / f"{name}.png").read_bytes().startswith(b"\x89PNG\r\n\x1a\n")
            assert hashlib.sha256(rom.read_bytes()).digest() == before


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
