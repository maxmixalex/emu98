"""Optional cold boot, real USB, G1A and GPIO test with a fresh OS 3.50 or 3.71 prefix."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

# Captures reviewed at the E98Q screen. Never derive expected pixels from the debugger.
FRAMES = {
    "835A": (2, "a18f65f055f8faa7c9841d830831caee13033428a7b82c7eeac98ed0306fa6c6"),
    "837A": (4, "0d61fe5b03dc3fbc80c7aa6b0ece8b9abd64e1aa6d43d2af547890737b37c50d"),
    "838A": (6, "2b57b53679398748f45d9edcc54944b3c55420dbb31d6dda4e994ef10ae89341"),
}


def run(cli: Path, rom: Path, addin: Path, folder: Path) -> None:
    original = rom.read_bytes()
    board = bytes(x & 127 for x in original[0x300:0x304]).decode("ascii")
    level, digest = FRAMES[board]
    args = [
        str(cli),
        str(rom),
        "--virtual-unit",
        "--cycles",
        "300000000",
        "--msc-import",
        str(addin),
        "E98Q.G1A",
    ]
    # Complete the OS registration dialog. Start next to LINK, move to the
    # first installed Add-in and request another sample with EXE.
    keys = [
        ("EXE", 150),
        ("EXIT", 100),
        ("MENU", 40),
        ("DOWN", 30),
        ("DOWN", 30),
        ("RIGHT", 30),
    ]
    # The French 3.71 menu adds EXE-MAT before PROBA. E98Q moves
    # one column to the right, while the probe LCD must stay identical.
    if board == "835A" and original[0x10020:0x10025] == b"03.71":
        keys.append(("RIGHT", 30))
    keys.append(("EXE", 50))
    for key, cycles in keys:
        args.extend(("--key", key, "--cycles", str(cycles * 1_000_000)))
    result = subprocess.run(
        [
            *args,
            "--frame",
            "first.pbm",
            "--key",
            "EXE",
            "--cycles",
            "30000000",
            "--frame",
            "q.pbm",
            "--replay",
            "-",
            "--key",
            "EXIT",
            "--cycles",
            "100000000",
            "--msc-export",
            "E98Q.G1A",
            "copy.g1a",
        ],
        input="port-list\n",
        cwd=folder,
        text=True,
        capture_output=True,
        timeout=300,
    )
    assert result.returncode == 0, result.stderr
    ports, status = map(json.loads, result.stdout.splitlines())
    assert status["exceptions"] == status["illegal"] == 0
    values = {p["name"]: p for p in ports["ports"]}
    assert values["PQCR"]["value"] == 255
    assert values["PQDR"]["pins"] == level
    assert (folder / "first.pbm").read_bytes() == (folder / "q.pbm").read_bytes()
    assert hashlib.sha256((folder / "q.pbm").read_bytes()).hexdigest() == digest
    assert (folder / "copy.g1a").read_bytes() == addin.read_bytes()
    assert rom.read_bytes() == original
    print(f"PASS {board} E98Q read twice, CPU and debugger agree on {level:03b}, USB round trip")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="emu98-q-") as tmp:
        run(
            Path(sys.argv[1]).resolve(),
            Path(sys.argv[2]).resolve(),
            Path(sys.argv[3]).resolve(),
            Path(tmp),
        )
