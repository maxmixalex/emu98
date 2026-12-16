"""Local FD10 Pro 1.00 acceptance with the optional CASIO PREINST.g1m package."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path


def run(cli: Path, rom: Path, work: Path, programs: Path | None) -> None:
    original = rom.read_bytes()
    identity = json.loads(subprocess.check_output([cli, "--identify", rom]))
    assert identity["observed_board_code"] == "fx-FD10 Pro"
    assert identity["sha256"] == hashlib.sha256(original).hexdigest()
    assert identity["sd_enabled"]
    commands: list[str] = []

    def keys(sequence: str) -> None:
        for key in sequence.split():
            commands.extend([f"tap {key}", "wait 19000000"])

    def execute() -> None:
        result = subprocess.run(
            [cli, rom, "--replay", "-"],
            cwd=work,
            input="\n".join(commands) + "\n",
            text=True,
            capture_output=True,
            timeout=360,
        )
        assert not result.returncode, result.stderr[:300]
        state = json.loads(result.stdout.splitlines()[-1])
        assert state["exceptions"] == state["illegal"] == 0
        assert not state["usb"]["attached"]
        assert rom.read_bytes() == original
        commands.clear()

    def lcd(name: str, digest: str) -> None:
        # Hash raw LCD bits, independent of the skin, font and colour palette.
        assert hashlib.sha256((work / name).read_bytes()).hexdigest() == digest, name

    commands.extend(["wait 50000000"] * 6)
    keys("F6 F1 F1 F6")
    commands.extend(["wait 100000000", "snapshot-save main"])
    keys("1 2 + 3 EXE")
    commands.extend(["shot sum.pbm", "snapshot-load main", "storage-list"])
    execute()
    lcd("sum.pbm", "2b6de0188c72f76437442fa26241a1b1f90c6bc50184846d80919a9361e69d74")
    if not programs:
        return

    package = programs.read_bytes()
    (work / "PREINST.g1m").write_bytes(package)
    commands.extend(["snapshot-load main", "storage-import PREINST.g1m", "snapshot-save imported"])
    keys("EXIT 5 F2 F1 F2 1")
    commands.append("wait 100000000")
    keys("EXIT MENU 2 SIDE_DOWN SIDE_UP SIDE_EXE 0 EXE 0 EXE 0 EXE 1 EXE")
    commands.append("shot distance.pbm")
    keys("EXE")
    commands.append("shot angle.pbm")
    execute()
    lcd("distance.pbm", "8b90a1f6d3e58ae2114087bcb4e74dc8134ebbb881e1629fe6e448152a5f9734")
    lcd("angle.pbm", "baceeb38f4c185a8229f012b24846eea23bd08c2a9112ebd310384e8740cf62b")

    # Write the installed package to the card via MEMORY. Read it back
    # separately through USB with that same host file still mounted.
    card = work / "card.img"
    subprocess.run([cli, "--create-sd-image", "32", card], check=True)
    commands.extend(["snapshot-load imported", "sd-insert card.img", "wait 100000000"])
    keys("EXIT 5 F2 F1 F2 2")
    commands.append("wait 100000000")
    keys("F1")
    commands.append("wait 200000000")
    keys("EXIT EXIT F3")
    commands.extend(["wait 100000000", "sd-flush"])
    execute()
    data = card.read_bytes()
    assert package in data
    commands.extend(
        ["snapshot-load main", "sd-insert card.img", "wait 100000000", "storage-import PREINST.g1m"]
    )
    keys("EXIT")
    commands.extend(["storage-export PREINST.g1m copy.g1m", "sd-flush"])
    execute()
    assert (work / "copy.g1m").read_bytes() == package
    assert card.read_bytes() == data


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4):
        raise SystemExit("native_fd10.py CLI ROM [PREINST.g1m]")
    with tempfile.TemporaryDirectory() as temp:
        run(
            Path(sys.argv[1]).resolve(),
            Path(sys.argv[2]).resolve(),
            Path(temp),
            Path(sys.argv[3]) if len(sys.argv) == 4 else None,
        )
    print("FD10 Pro native checks passed")
