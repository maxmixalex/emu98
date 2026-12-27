"""Run GIII storage edits in separate processes with private snapshot handoffs."""

import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path


def run(test: Path, rom: Path) -> None:
    digest = hashlib.sha256(rom.read_bytes()).digest()
    with tempfile.TemporaryDirectory(prefix="emu98-giii-storage-") as work:
        for stage in ("programs", "prepare", "copy", "cleanup"):
            subprocess.run([test, rom, stage], check=True, cwd=work, timeout=400)
            assert hashlib.sha256(rom.read_bytes()).digest() == digest


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
