"""Opt-in CG100 / GRAPH MATH+ / fx-1AU GRAPH acceptance with a private Calculate snapshot."""

import argparse
import hashlib
import tempfile
from pathlib import Path

from emu98_agent import AgentError, Calculator
from emu98_agent.client import object_record


def test(exe: Path, rom: Path, idle: Path, usb: bool, model: str) -> None:
    original = [hashlib.sha256(p.read_bytes()).digest() for p in (rom, idle)]
    with Calculator(rom, model=model, strict_mmio=True, executable=exe, timeout=600) as calc:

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
        if model == "fx1au":
            keys("1", "/", "2", "EXE")
            fraction = calc.capture()
            keys("FORMAT")
            assert calc.capture() != fraction
            keys("FORMAT")
            assert calc.capture() == fraction
            calc.load_state(idle)
        keys("HOME")
        home = calc.capture()
        assert home != initial
        # Python is tile 14 in Australia, 12 internationally and 6 in France.
        # Older cg100 snapshots also used the shared French resource.
        with rom.open("rb") as stream:
            stream.seek(0x300)
            product = stream.read(4)
        if model == "fx1au":
            assert product == b"877\0"
            keys("DOWN", "DOWN", "DOWN", "RIGHT", "OK")
        elif product == b"876\0":
            keys("DOWN", "DOWN", "RIGHT", "RIGHT", "RIGHT", "OK")
        else:
            keys("DOWN", "RIGHT", "OK")
        editor = calc.capture()
        keys("NEXTTAB")
        shell = calc.capture()
        keys("1", "+", "2", "EXE")
        assert len({initial, home, editor, shell, calc.capture()}) == 5
        status = calc.status()
        assert not (status["illegal"] or status["exceptions"] or status["unknown_mmio"])
        print(f"PASS {model} native variables, edit, HOME and Python shell input", flush=True)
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
                        raise AssertionError("invalid CG storage edit accepted")
                renamed = "CHECK.BIN"
                calc.call("storage.rename", {"guest_path": probe.name, "new_path": renamed})
                received = root / "received.bin"
                calc.call("storage.export", {"guest_path": renamed, "path": str(received)})
                assert probe.read_bytes() == received.read_bytes()
                calc.call("storage.delete", {"guest_paths": [renamed]})
                final = object_record(calc.call("storage.list", {}))
                assert first == final
                print(
                    f"PASS {model} FAT12 write, rollback, protected Main Memory, rename, export and delete"
                )
    assert original == [hashlib.sha256(p.read_bytes()).digest() for p in (rom, idle)]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli", type=Path)
    parser.add_argument("rom", type=Path)
    parser.add_argument("idle", type=Path)
    parser.add_argument("--model", choices=("cg100", "fx1au", "graphmathplus"), default="cg100")
    parser.add_argument("--usb", action="store_true")
    args = parser.parse_args()
    test(args.cli, args.rom, args.idle, args.usb, args.model)
