"""Opt-in stock SH3 LINK regression. No host protocol responder for the file transfer."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


def test(executable: Path, rom: Path, size: int) -> None:
    prefix = rom.read_bytes()
    assert len(prefix) in (0x250000, 0x270000)
    assert sum(prefix[0x10000:0x24FFF8]) == int.from_bytes(prefix[0x24FFF8:0x24FFFC], "big")
    payload = bytes((i * 53 + 17) % 256 for i in range(size))
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        (folder / "archive.bin").write_bytes(prefix.ljust(0x400000, b"\xff"))
        (folder / "E98LINK.G1L").write_bytes(payload)

        def run(args: list[str], script: list[str]) -> list[dict[str, Any]]:
            result = subprocess.run(
                [str(executable), *args],
                input="\n".join(script) + "\n",
                cwd=folder,
                capture_output=True,
                text=True,
                timeout=100,
                check=False,
            )
            assert result.returncode == 0, "Native SH3 LINK guest execution failed"
            return [json.loads(line) for line in result.stdout.splitlines()]

        initial = ["wait 25000000"]
        for key in ("F6", "EXE", "MENU"):
            initial.extend((f"tap {key}", "wait 15000000"))
        initialized = run(
            ["archive.bin", "--strict-mmio", "--replay", "-"],
            [*initial, "flash-save clean.bin"],
        )[-1]
        assert initialized["illegal"] == initialized["exceptions"] == 0
        assert not initialized["unknown_mmio"]
        clean = (folder / "clean.bin").read_bytes()
        assert clean[:0x250000] == prefix[:0x250000]
        # Check stock resource/archive file classes using the same native
        # import and cold-readback path (payloads are not executed).
        extensions = ("G1E", "G1L", "G1N", "G1M", "BIN")
        files = [f"RESOURCE.{extension}" for extension in extensions]
        for name in files:
            (folder / name).write_bytes(b"resource test data")
        run(
            ["clean.bin", "--strict-mmio", "--replay", "-"],
            ["wait 25000000", "storage-import " + " ".join(files), "flash-save resources.bin"],
        )
        run(
            ["resources.bin", "--strict-mmio", "--replay", "-"],
            [f"storage-export {name} check-{name}" for name in files],
        )
        assert all(
            (folder / f"check-{name}").read_bytes() == b"resource test data" for name in files
        )
        # Test native receiver's protocol and clock negotiation independently.
        script = ["wait 25000000", "serial-enable"]
        for key in ("MENU", "E", "F4", "F2", "F2"):
            script.extend((f"tap {key}", "wait 12000000"))
        data = b"0" * 12 + b"060401000000" + b"115200EVEN1"
        settings = b"\x01021" + f"{len(data):04X}".encode() + data
        settings += f"{(-sum(settings[1:])) & 255:02X}".encode()
        script.extend(
            (
                "serial-status",
                "serial-rx 053030303730",
                "wait 12000000",
                "serial-tx",
                f"serial-rx {settings.hex()}",
                "wait 18000000",
                "serial-tx",
                "serial-status",
                "serial-rx 013031303646",
                "wait 18000000",
                "serial-tx",
                "serial-rx 183030303730",
                "wait 12000000",
                "serial-tx",
                "serial-status",
            )
        )
        start, ack, negotiation, config, info, final_ack, closed, state = run(
            ["clean.bin", "--strict-mmio", "--replay", "-"], script
        )
        assert start["baud"] == 9600 and start["mode"] & 0x78 == 8
        assert ack["hex"] == negotiation["hex"] == final_ack["hex"] == "063030303730"
        assert config["baud"] == 115200 and config["mode"] & 0x78 == 32
        packet = bytes.fromhex(info["hex"])
        assert len(packet) == 174 and packet[:8] == b"\x0602100A4"
        assert (sum(packet[1:-2]) + int(packet[-2:], 16)) & 255 == 0
        assert closed["control"] == closed["incoming"] == closed["outgoing"] == 0
        assert state["illegal"] == state["exceptions"] == 0 and not state["unknown_mmio"]
        # Two original LINK apps exchange data through the simulated wire only.
        run(
            ["clean.bin", "--strict-mmio", "--import", "E98LINK.G1L", "--replay", "-"],
            ["flash-save sender.bin"],
        )
        script = ["disconnect", "wait 25000000"]
        for key in ("MENU", "E", "F4", "F2"):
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
                "right flash-save received.bin",
                "right storage-export E98LINK.G1L readback.bin",
                "left storage-export E98LINK.G1L source.bin",
            )
        )
        records = run(["--serial-pair", "sender.bin", "clean.bin", "--replay", "-"], script)
        waits = [r for r in records if "left_to_right" in r]
        sent = sum(r["left_to_right"] for r in waits)
        replies = sum(r["right_to_left"] for r in waits)
        assert sent >= size and replies > 0
        assert all(r["left_dropped"] == r["right_dropped"] == 0 for r in waits)
        ports = [r for r in records if "baud" in r]
        assert len(ports) == 3 and not ports[0]["connected"] and ports[0]["baud"] == 9600
        assert all(p["connected"] and p["baud"] == 115200 and p["control"] == 0 for p in ports[1:])
        assert (folder / "readback.bin").read_bytes() == payload
        assert (folder / "source.bin").read_bytes() == payload
        assert (folder / "received.bin").read_bytes()[:0x250000] == prefix[:0x250000]
        assert all(
            records[-1][side]["illegal"] == records[-1][side]["exceptions"] == 0
            and not records[-1][side]["unknown_mmio"]
            for side in ("left", "right")
        )
        print(
            f"SH3 native LINK: {rom.name}; {size} bytes identical, wire {sent}/{replies}; zero drops"
        )
    assert hashlib.sha256(rom.read_bytes()).digest() == hashlib.sha256(prefix).digest()


if __name__ == "__main__":
    test(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), int(sys.argv[3]))
