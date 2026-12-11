"""Opt-in mixed-clock native LINK round trip using local stock archive prefixes."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

SH4_ARCHIVE = "7155eabd498a33646b582b9b5473b1d708ccaeb535d0b95147553b5cbe9d803b"
PROTECTED = 0x250000


def test(executable: Path, sh3: Path, sh4: Path, size: int) -> None:
    prefixes = [sh3.read_bytes(), sh4.read_bytes()]
    for prefix in prefixes:
        assert len(prefix) in (0x250000, 0x270000)
        assert sum(prefix[0x10000:0x24FFF8]) == int.from_bytes(prefix[0x24FFF8:0x24FFFC], "big")
    # Identify the exact test fixture, not a restriction on the cable itself.
    assert hashlib.sha256(prefixes[1]).hexdigest() == SH4_ARCHIVE
    payload = bytes((i * 53 + 17) % 256 for i in range(size))
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        (folder / "E98LINK.G1L").write_bytes(payload)

        def run(args: list[str], script: list[str]) -> list[dict[str, Any]]:
            result = subprocess.run(
                [str(executable), *args],
                input="\n".join(script) + "\n",
                cwd=folder,
                capture_output=True,
                text=True,
                timeout=120,
                check=False,
            )
            assert result.returncode == 0, (
                f"Native mixed LINK guest execution failed: {result.stderr}"
            )
            return [json.loads(line) for line in result.stdout.splitlines()]

        for side, prefix in zip(("sh3", "sh4"), prefixes, strict=True):
            archive = f"archive-{side}.bin"
            (folder / archive).write_bytes(prefix.ljust(0x400000, b"\xff"))
            args = [archive, "--strict-mmio"] if side == "sh3" else [archive, "--nor-timed"]
            script = [f"wait {25000000 if side == 'sh3' else 50000000}"]
            for key in ("F6", "EXE", "MENU"):
                script.extend((f"tap {key}", "wait 15000000"))
            state = run([*args, "--replay", "-"], [*script, f"flash-save clean-{side}.bin"])[-1]
            assert state["illegal"] == state["exceptions"] == 0
            assert side != "sh3" or not state["unknown_mmio"]
            assert (folder / f"clean-{side}.bin").read_bytes()[:PROTECTED] == prefix[:PROTECTED]

        run(
            ["clean-sh3.bin", "--strict-mmio", "--import", "E98LINK.G1L", "--replay", "-"],
            ["flash-save sender-sh3.bin"],
        )

        def transfer(sender: str, receiver: str, output: str, sh3_side: str) -> None:
            # Both original LINK apps are initially unplugged. The mixed pair's
            # wait unit is the faster endpoint's 30 MHz cycle, regardless of order.
            script = ["disconnect", "wait 50000000"]
            for key in ("MENU", "E", "F4", "F2"):
                script.extend((f"left tap {key}", f"right tap {key}", "wait 24000000"))
            for key in ("F1", "F2", "F1", "DOWN", "DOWN", "F1", "F6"):
                script.extend((f"left tap {key}", "wait 24000000"))
            script.extend(
                ("right tap F2", "wait 24000000", "right serial-status", "connect", "left tap F1")
            )
            script.extend(["wait 45000000"] * 8)
            script.extend(
                (
                    "left serial-status",
                    "right serial-status",
                    "disconnect",
                    f"right flash-save {output}",
                )
            )
            records = run(["--serial-pair", sender, receiver, "--replay", "-"], script)
            waits = [r for r in records if "left_to_right" in r]
            sent = sum(r["left_to_right"] for r in waits)
            replies = sum(r["right_to_left"] for r in waits)
            assert sent >= size and replies > 0
            assert all(r["left_dropped"] == r["right_dropped"] == 0 for r in waits)
            ports = [r for r in records if "baud" in r]
            assert len(ports) == 3 and not ports[0]["connected"] and ports[0]["baud"] == 9600
            assert all(
                p["connected"] and p["baud"] == 115200 and p["control"] == 0 for p in ports[1:]
            )
            assert all(
                records[-1][side]["illegal"] == records[-1][side]["exceptions"] == 0
                for side in ("left", "right")
            )
            assert not records[-1][sh3_side]["unknown_mmio"]
            # The SH4A fixture is not a strict-MMIO-qualified image. Report its
            # unmodeled registers rather than confusing a LINK pass with full boot qualification.
            other = "right" if sh3_side == "left" else "left"
            print(f"SH4A unmodeled MMIO: {records[-1][other]['unknown_mmio']}")
            received = (folder / output).read_bytes()
            before = (folder / receiver).read_bytes()
            assert received[:PROTECTED] == before[:PROTECTED]
            assert payload not in before and received[PROTECTED:].count(payload) == 1
            print(
                f"Mixed LINK {sender} -> {receiver}: wire {sent}/{replies}, {size} bytes, zero drops"
            )

        transfer("sender-sh3.bin", "clean-sh4.bin", "received-sh4.bin", "left")
        # Cold boot the received SH4A image and send its native file back. This
        # independently exercises the stock SH4A directory/file read path.
        transfer("received-sh4.bin", "clean-sh3.bin", "received-sh3.bin", "right")
        run(
            ["received-sh3.bin", "--strict-mmio", "--replay", "-"],
            ["storage-export E98LINK.G1L readback.bin"],
        )
        assert (folder / "readback.bin").read_bytes() == payload
        print(f"Native cold SH3 export after SH4A round trip: {sh3.name}, {size} bytes identical")
    assert sh3.read_bytes() == prefixes[0] and sh4.read_bytes() == prefixes[1]


if __name__ == "__main__":
    test(
        Path(sys.argv[1]).resolve(),
        Path(sys.argv[2]).resolve(),
        Path(sys.argv[3]).resolve(),
        int(sys.argv[4]),
    )
