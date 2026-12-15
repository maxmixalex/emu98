"""Exercise the GIII desktop and file dialogs with a fresh output directory per run."""

import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path


def run(qt: Path, rom: Path) -> None:
    before = hashlib.sha256(rom.read_bytes()).digest()
    firmware = rom.read_bytes()
    if firmware[0x300:0x304] == b"\xb838A":
        for finish, variant in (("PK", "pink"), ("WE", "white")):
            with tempfile.TemporaryDirectory(prefix="emu98-giii-color-") as folder:
                copy = Path(folder) / f"fx-9750GIII-{finish}.bin"
                copy.write_bytes(firmware)
                result = subprocess.run(
                    [qt, "--self-test-giii", copy, folder],
                    check=True,
                    timeout=300,
                    text=True,
                    stdout=subprocess.PIPE,
                )
                assert f"builtin:variant/9750-giii-{variant} " in result.stdout
                assert copy.read_bytes() == firmware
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
