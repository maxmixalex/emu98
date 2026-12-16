"""Opt-in CG100 / GRAPH MATH+ acceptance with a private Calculate snapshot."""

import hashlib
import sys
import tempfile
from pathlib import Path

from emu98_agent import AgentError, Calculator
from emu98_agent.client import object_record


def test(exe: Path, rom: Path, idle: Path, usb: bool) -> None:
    original = [hashlib.sha256(p.read_bytes()).digest() for p in (rom, idle)]
    with Calculator(rom, model="cg100", strict_mmio=True, executable=exe, timeout=600) as calc:

        def keys(*sequence: str) -> None:
            for key in sequence:
                calc.tap(key)
                calc.run(50_000_000)

        def scalars() -> dict[str, object]:
            entries = object_record(calc.call("debug.basic.scalars", {}))["variables"]
            assert isinstance(entries, list) and len(entries) == 26
            return {str(object_record(v)["name"]): object_record(v)["value"] for v in entries}

        calc.load_state(idle)
        initial = calc.capture()
        keys(*"12345", "SHIFT", "XTT", "A", "EXE", *"67890", "SHIFT", "XTT", "B", "EXE")
        before = scalars()
        assert before["A"] == "12345" and before["B"] == "67890"
        calc.call("debug.basic.edit", {"name": "A", "value": "5"})
        assert scalars() == before | {"A": "5"}
        keys("A", "+", "B", "SHIFT", "XTT", "C", "EXE")
        assert scalars()["C"] == "67895"
        calc.load_state(idle)
        assert calc.capture() == initial
        keys("HOME")
        home = calc.capture()
        assert home != initial
        keys("DOWN", "RIGHT", "OK")
        editor = calc.capture()
        keys("NEXTTAB")
        shell = calc.capture()
        keys("1", "+", "2", "EXE")
        assert len({initial, home, editor, shell, calc.capture()}) == 5
        status = calc.status()
        assert not (status["illegal"] or status["exceptions"] or status["unknown_mmio"])
        print("PASS CG100 native variables, edit, HOME and Python shell input", flush=True)
        if usb:
            calc.load_state(idle)
            with tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                probe = root / "E98USB.BIN"
                probe.write_bytes(bytes(range(256)) * 17 + bytes(1935))
                initial_state = calc.status(), calc.capture()
                first = object_record(calc.call("storage.list", {}))
                assert (calc.status(), calc.capture()) == initial_state
                assert first.get("free_bytes")
                calc.call("storage.import", {"paths": [str(probe)]})
                for method, params in (
                    ("storage.import", {"paths": [str(probe)]}),
                    ("storage.delete", {"guest_paths": [probe.name, "MISSING.BIN"]}),
                    ("storage.delete", {"guest_paths": ["@MainMem/SETUP.g4m"]}),
                ):
                    prior = calc.status(), calc.capture()
                    try:
                        calc.call(method, dict(params))
                    except AgentError:
                        assert (calc.status(), calc.capture()) == prior
                    else:
                        raise AssertionError("invalid CG100 storage edit accepted")
                renamed = "CHECK.BIN"
                calc.call("storage.rename", {"guest_path": probe.name, "new_path": renamed})
                received = root / "received.bin"
                calc.call("storage.export", {"guest_path": renamed, "path": str(received)})
                assert probe.read_bytes() == received.read_bytes()
                calc.call("storage.delete", {"guest_paths": [renamed]})
                final = object_record(calc.call("storage.list", {}))
                assert first == final
                print(
                    "PASS CG100 FAT12 write, rollback, protected Main Memory, rename, export and delete"
                )
    assert original == [hashlib.sha256(p.read_bytes()).digest() for p in (rom, idle)]


if __name__ == "__main__":
    if len(sys.argv) not in (4, 5) or (len(sys.argv) == 5 and sys.argv[4] != "--usb"):
        raise SystemExit("usage: native_cg100.py CLI ROM IDLE_STATE [--usb]")
    test(Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]), len(sys.argv) == 5)
