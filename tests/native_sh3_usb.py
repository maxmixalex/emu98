"""Exercise the native SH7355 USB function driver and Protocol 7 file exchange."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


def test(executable: Path, rom: Path, variant: bool = False) -> None:
    original = rom.read_bytes()
    assert len(original) in (0x250000, 0x270000)
    prefix = original
    assert sum(prefix[0x10000:0x24FFF8]) == int.from_bytes(prefix[0x24FFF8:0x24FFFC], "big")
    if variant:
        modified = bytearray(prefix)
        assert modified[0x24FFF4] == 0xFF
        modified[0x24FFF4] = 0xFE
        modified[0x24FFF8:0x24FFFC] = sum(modified[0x10000:0x24FFF8]).to_bytes(4, "big")
        prefix = bytes(modified)
    payload = bytes((i * 53 + 17) % 256 for i in range(8193))
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        (folder / "archive.bin").write_bytes(prefix.ljust(0x400000, b"\xff"))
        (folder / "payload.g1l").write_bytes(payload)

        def run(image: str, script: list[str]) -> list[dict[str, Any]]:
            result = subprocess.run(
                [str(executable), image, "--strict-mmio", "--replay", "-"],
                input="\n".join(script) + "\n",
                cwd=folder,
                capture_output=True,
                text=True,
                timeout=180,
                check=False,
            )
            assert result.returncode == 0, f"Native SH7355 USB failed: {result.stderr}"
            records = [json.loads(line) for line in result.stdout.splitlines()]
            state = records[-1]
            assert state["illegal"] == state["exceptions"] == 0 and not state["unknown_mmio"]
            return records

        def keys(sequence: tuple[str, ...], delay: int) -> list[str]:
            return [command for key in sequence for command in (f"tap {key}", f"wait {delay}")]

        run(
            "archive.bin",
            ["wait 25000000", *keys(("F6", "EXE", "MENU"), 15000000), "flash-save clean.bin"],
        )
        assert (folder / "clean.bin").read_bytes()[:0x250000] == prefix[:0x250000]
        records = run(
            "clean.bin",
            [
                "wait 25000000",
                "usb-connect on",
                "wait 1000000",
                *keys(("MENU", "E", "F4", "F1", "F2"), 12000000),
                "usb-enumerate",
                "usb-list",
                "usb-free",
                "usb-put E98USB.G1L payload.g1l",
                "usb-get E98USB.G1L received.g1l",
                "usb-list",
                "snapshot-save attached.state",
                "snapshot-load attached.state",
                "usb-get E98USB.G1L restored.g1l",
                "usb-end",
                "usb-connect off",
                "wait 20000000",
                "flash-save copied.bin",
            ],
        )
        assert records[1]["free_bytes"] >= len(payload)
        assert any(
            entry["name"].upper() == "E98USB.G1L" and entry["size"] == len(payload)
            for entry in records[2]["entries"]
        )
        for name in ("received.g1l", "restored.g1l"):
            assert (folder / name).read_bytes() == payload
        assert not records[-1]["usb"]["attached"] and not records[-1]["usb"]["p7_active"]
        assert (folder / "copied.bin").read_bytes()[:0x250000] == prefix[:0x250000]
        run("copied.bin", ["wait 25000000", "storage-export E98USB.G1L cold.g1l"])
        assert (folder / "cold.g1l").read_bytes() == payload
        assert hashlib.sha256(rom.read_bytes()).digest() == hashlib.sha256(original).digest()
        print(
            f"{rom.name}: SH7355 USB Protocol 7 roundtrip, attached snapshot, cold Bfile readback PASS"
        )


if __name__ == "__main__":
    test(
        Path(sys.argv[1]).resolve(),
        Path(sys.argv[2]).resolve(),
        "--metadata-variant" in sys.argv[3:],
    )
