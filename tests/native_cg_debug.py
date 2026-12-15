"""Opt-in, private-input CG BASIC and USB regression.

Start at idle Run-Matrix with an empty program list and storage root. The
original firmware and state are read-only. All actions use public SDK calls.
"""

import hashlib
import struct
import sys
import tempfile
from pathlib import Path

from emu98_agent import Calculator
from emu98_agent.client import object_record


def check_disk(disk: bytes, payload: bytes) -> None:
    """Independently walk the native FAT16 root and a two-cluster probe."""
    assert len(disk) % 512 == 0 and disk[510:512] == b"\x55\xaa"
    start, sectors = struct.unpack_from("<II", disk, 454)
    assert start > 0 and (start + sectors) * 512 <= len(disk)
    boot = disk[start * 512 : (start + 1) * 512]
    width, spc, reserved, copies, entries = struct.unpack_from("<HBHBH", boot, 11)
    assert width == 512 and spc and copies == 2 and boot[510:] == b"\x55\xaa"
    fat_size = struct.unpack_from("<H", boot, 22)[0] * width
    fat = (start + reserved) * width
    root = fat + copies * fat_size
    data = root + (entries * 32 + 511) // 512 * 512
    contents = {disk[i : i + 11]: i for i in range(root, root + entries * 32, 32)}
    assert disk[contents[b"@MAINMEM   "] + 11] & 16
    cluster, size = struct.unpack_from("<HI", disk, contents[b"CGPROBE BIN"] + 26)
    assert size == len(payload) > spc * width
    readback = bytearray()
    while len(readback) < size:
        assert 2 <= cluster < fat_size // 2
        offset = data + (cluster - 2) * spc * width
        assert offset + spc * width <= len(disk)
        readback.extend(disk[offset : offset + spc * width])
        first = struct.unpack_from("<H", disk, fat + 2 * cluster)[0]
        assert first == struct.unpack_from("<H", disk, fat + fat_size + 2 * cluster)[0]
        cluster = first
    assert cluster >= 0xFFF8 and readback[:size] == payload


def test(exe: Path, rom: Path, model: str, idle: Path, usb: bool) -> None:
    original = [hashlib.sha256(p.read_bytes()).digest() for p in (rom, idle)]
    with Calculator(rom, model=model, strict_mmio=True, executable=exe, timeout=600) as calc:

        def keys(*sequence: str) -> None:
            for key in sequence:
                calc.tap(key)
                calc.run(50_000_000)

        def debug() -> dict[str, object]:
            return object_record(calc.call("debug.basic.state", {}))

        def create(*source: str) -> None:
            calc.load_state(idle)
            keys("MENU", "B", "F3", "SIN", "EXE", *source, "EXIT")
            calc.call("debug.basic.breakpoint.add", {"program": "D", "offset": 0})
            assert debug()["lifecycle_supported"]
            keys("F1")

        def step(method: str) -> None:
            calc.call("debug.basic." + method, {})
            calc.run(20_000_000)

        def stopped(line: int) -> None:
            assert calc.status()["breakpoint"]
            state = debug()
            frame = {"program": "D", "offset": 4 * (line - 1), "line": line}
            assert state["frames"] == [frame] and state["location"] == frame | {"end": False}

        def scalars() -> dict[str, object]:
            entries = object_record(calc.call("debug.basic.scalars", {}))["variables"]
            assert isinstance(entries, list) and len(entries) == 26
            return {str(object_record(v)["name"]): object_record(v)["value"] for v in entries}

        calc.load_state(idle)
        keys(*"12345", "STORE", "A", "EXE", *"67890", "STORE", "B", "EXE")
        before_edit = scalars()
        assert before_edit["A"] == "12345" and before_edit["B"] == "67890"
        calc.call("debug.basic.edit", {"name": "A", "value": "5"})
        assert scalars() == before_edit | {"A": "5"}
        keys("A", "+", "B", "STORE", "C", "EXE")
        assert scalars()["C"] == "67895"
        print(f"PASS {model} scalar edit consumed by Run-Matrix", flush=True)

        create("1", "+", "2", "EXE", "3", "+", "4", "EXE", "5", "+", "6")
        stopped(1)
        step("next")
        stopped(2)
        step("step_over")
        stopped(3)
        step("next")
        result = debug()
        assert result["location"] is None and not result["next"]
        assert object_record(result["completion"])["reason"] == "completed"
        step("resume")
        assert calc.status()["sleeping"] and not calc.status()["breakpoint"]
        # Create A with a real Prog "D" call. PRGM's soft menu remains open
        # until the first two EXIT taps have returned to the editor.
        keys(
            "EXIT",
            "F3",
            "XTT",
            "EXE",
            "1",
            "+",
            "1",
            "EXE",
            "SHIFT",
            "VARS",
            "F2",
            "F1",
            "ALPHA",
            "EXP",
            "D",
            "ALPHA",
            "EXP",
            "EXE",
            "6",
            "+",
            "6",
            "EXIT",
            "EXIT",
            "EXIT",
        )
        calc.call("debug.basic.breakpoint.clear", {})
        calc.call("debug.basic.breakpoint.add", {"program": "A", "offset": 4})
        keys("F1")
        assert debug()["frames"] == [{"program": "A", "offset": 4, "line": 2}]
        step("next")
        assert debug()["frames"] == [
            {"program": "A", "offset": 8, "line": 2},
            {"program": "D", "offset": 0, "line": 1},
        ]
        step("step_out")
        assert debug()["frames"] == [{"program": "A", "offset": 9, "line": 3}]
        print(f"PASS {model} nested Prog call and step out", flush=True)
        create("1", "/", "0")
        stopped(1)
        step("next")
        error = object_record(debug()["completion"])
        assert error["reason"] == "error" and error["error_code"] == 3
        print(f"PASS {model} BASIC source, frames, stepping, completion and Math ERROR", flush=True)

        if usb:
            calc.load_state(idle)
            with tempfile.TemporaryDirectory() as directory:
                probe = Path(directory) / "CGPROBE.BIN"
                payload = hashlib.shake_256(b"emu98 CG USB").digest(6145)
                probe.write_bytes(payload)
                calc.call("storage.import", {"paths": [str(probe)]})
                before = calc.status(), calc.capture()
                output = Path(directory) / "cg disk.img"
                calc.call("usb.volume.export", {"path": str(output)})
                assert (calc.status(), calc.capture()) == before
                check_disk(output.read_bytes(), payload)
                print(f"PASS {model} USB FAT16, mirrored FAT and {len(payload)} bytes")
        status = calc.status()
        assert status["illegal"] == status["exceptions"] == 0 and not status["unknown_mmio"]
    assert original == [hashlib.sha256(p.read_bytes()).digest() for p in (rom, idle)]


if __name__ == "__main__":
    if len(sys.argv) not in (5, 6) or (len(sys.argv) == 6 and sys.argv[5] != "--usb"):
        raise SystemExit("usage: native_cg_debug.py CLI ROM MODEL IDLE_STATE [--usb]")
    test(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3], Path(sys.argv[4]), len(sys.argv) == 6)
