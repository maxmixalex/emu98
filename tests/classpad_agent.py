"""Opt-in ClassPad regression through the public Python and CLI interfaces."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from classpad_bw_boot import MENU_SHA256, SUM_SHA256
from emu98_agent import AgentError, Calculator
from emu98_agent.client import object_record


def check(condition: bool, label: str) -> None:
    if not condition:
        raise RuntimeError(label)


def main() -> None:
    exe, image = (Path(arg).resolve() for arg in sys.argv[1:])
    identity = json.loads(subprocess.check_output([exe, "--identify", image]))
    check(identity["profile"] == "classpad-330-plus", "Identification")
    with (
        tempfile.TemporaryDirectory() as tmp,
        Calculator(image, executable=exe, model=identity["profile"], timeout=180) as calc,
    ):
        root = Path(tmp)
        info = calc.info()
        check(info["width"] == 160 and info["panel_height"] == 270, "Panel metadata")
        addr: dict[str, object] = {"address": 0xA0000000}
        calc.call("debug.breakpoint.add", addr)
        check(calc.run(20)["cycles"] == 0, "Reset breakpoint")
        calc.call("debug.breakpoint.clear", {})
        state = root / "reset.e98state"
        calc.save_state(state)
        calc.call("machine.step", {})
        check(calc.status()["cycles"] == 1, "Step")
        calc.load_state(state)
        check(calc.status()["cycles"] == 0, "Restore")
        original = state.read_bytes()
        state.write_bytes(original[:-1] + b"?")
        try:
            calc.load_state(state)
        except AgentError:
            pass
        else:
            raise RuntimeError("Invalid state accepted")
        check(calc.status()["cycles"] == 0, "Atomic restore")
        check(
            len(str(object_record(calc.call("memory.read", addr | {"count": 4}))["hex"])) == 8,
            "Read",
        )
        check(
            "rows" in object_record(calc.call("debug.disassemble", addr | {"count": 2})),
            "Disassembly",
        )
        calc.call("machine.setup", {})
        check(hashlib.sha256(calc.capture("pbm")).hexdigest() == MENU_SHA256, "Menu")
        calc.call("flash.save", {"path": root / "formatted.bin"})
        check((root / "formatted.bin").stat().st_size == 0x2000000, "Flash export")
        for x, y, delay in [
            (34, 38, 29600000),
            (12, 254, 9600000),
            (45, 138, 14600000),
            (110, 195, 0),
            (140, 195, 0),
            (124, 195, 0),
            (148, 221, 7400000),
        ]:
            calc.touch(x, y)
            if delay:
                calc.run(delay)
        check(hashlib.sha256(calc.capture("pbm")).hexdigest() == SUM_SHA256, "2+3")
        check(calc.capture()[16:24] == bytes.fromhex("000000a0000000f0"), "PNG dimensions")
        frame = object_record(calc.call("display.capture", {"format": "raw"}))
        check(frame["height"] == 240 and len(str(frame["data"])) == 6400, "Frame")
        calc.call("touch.down", {"x": 1, "y": 1})
        calc.call("touch.move", {"x": 159, "y": 269})
        check(calc.status()["pen_down"] is True, "Drag")
        calc.call("touch.up", {})
        final = calc.status()
        check(not final["pen_down"] and not final["exceptions"] and not final["illegal"], "CPU")
        print(final, flush=True)
        calc.call("machine.restart", {})
        calc.run(50000000)
        check(calc.status()["nor_erases"] == 0, "Cold restart reformatted flash")


if __name__ == "__main__":
    main()
