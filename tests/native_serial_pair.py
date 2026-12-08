"""Opt-in owned-ROM storage transfer: two native LINK applications, no host ACKs."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


def test(executable: str, rom: Path, size: int, timed: bool = True) -> None:
    reference = hashlib.sha256(rom.read_bytes()).hexdigest()
    assert reference == "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac"
    payload = bytes((i * 53 + 17) % 256 for i in range(size))
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        (folder / "E98LINK.G1L").write_bytes(payload)

        def run(args: list[str], script: list[str]) -> list[dict[str, Any]]:
            result = subprocess.run(
                [executable, *args],
                input="\n".join(script) + "\n",
                cwd=folder,
                capture_output=True,
                text=True,
                timeout=90,
                check=False,
            )
            assert result.returncode == 0, "Native serial pair guest execution failed"
            return [json.loads(line) for line in result.stdout.splitlines()]

        run([str(rom), "--import", "E98LINK.G1L", "--replay", "-"], ["flash-save sender.bin"])
        script = ["disconnect", "wait 25000000"]
        for key in ("DOWN", "DOWN", "DOWN", "RIGHT", "EXE", "F4", "F2"):
            script.extend((f"left tap {key}", f"right tap {key}", "wait 12000000"))
        for key in ("F1", "F2", "F1", "DOWN", "DOWN", "F1", "F6"):
            script.extend((f"left tap {key}", "wait 12000000"))
        script.extend(
            ("right tap F2", "wait 12000000", "right serial-status", "connect", "left tap F1")
        )
        script.extend(["wait 45000000"] * 4)
        script.extend(
            (
                "left serial-status",
                "right serial-status",
                "disconnect",
                "right serial-status",
                "right flash-save received.bin",
                "right storage-export E98LINK.G1L readback.bin",
                "left storage-export E98LINK.G1L source.bin",
            )
        )
        args = ["--serial-pair", "sender.bin", str(rom), "--replay", "-"]
        if not timed:
            args.append("--nor-compat")
        records = run(args, script)
        waits = [r for r in records if "left_to_right" in r]
        assert sum(r["left_to_right"] for r in waits) >= len(payload)
        assert sum(r["right_to_left"] for r in waits) > 0
        assert all(r["left_dropped"] == r["right_dropped"] == 0 for r in waits)
        ports = [r for r in records if "baud" in r]
        assert len(ports) == 4
        assert not ports[0]["connected"] and ports[0]["baud"] == 9600
        assert all(r["connected"] for r in ports[1:3]) and not ports[3]["connected"]
        assert all(r["baud"] == 115200 and r["control"] == 0 for r in ports[1:])
        assert (folder / "readback.bin").read_bytes() == payload
        assert (folder / "source.bin").read_bytes() == payload
        assert (folder / "received.bin").read_bytes()[:0x250000] == rom.read_bytes()[:0x250000]
        assert all(
            records[-1][side]["illegal"] == records[-1][side]["exceptions"] == 0
            for side in ("left", "right")
        )
        print(
            f"Native hotplug 3Pin ({'timed' if timed else 'compat'}): {len(payload)} bytes matched; "
            f"wire {sum(r['left_to_right'] for r in waits)}/"
            f"{sum(r['right_to_left'] for r in waits)} bytes; zero drops"
        )
    assert hashlib.sha256(rom.read_bytes()).hexdigest() == reference


if __name__ == "__main__":
    for timed in (True, False):
        for size in (777, 8193):
            test(str(Path(sys.argv[1]).resolve()), Path(sys.argv[2]).resolve(), size, timed)
