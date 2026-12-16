# SPDX-License-Identifier: GPL-3.0-only
"""Exercise an independently supplied ClassPad II image through the public interfaces."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from emu98_agent import AgentError, Calculator

MODELS = ("fx-cp400", "fx-cg500", "fx-cp400+e")
SPLASH = "20c93436c81074967a083ac4d15ed1a35bef8343f97b32291702ee1290daf899"


def check(ok: bool, what: str) -> None:
    if not ok:
        raise RuntimeError(what)


def main() -> None:
    cli, image = (Path(arg).resolve(strict=True) for arg in sys.argv[1:3])
    identity = json.loads(subprocess.check_output([cli, "--identify", image]))
    check(identity["compatible_profiles"] == list(MODELS), "shared ClassPad II image")
    with tempfile.TemporaryDirectory() as tmp:
        state = Path(tmp) / "startup.e98"
        for i, model in enumerate(MODELS):
            with Calculator(image, executable=cli, model=model, timeout=360) as calc:
                check(calc.info()["id"] == model, "explicit profile")
                if i == 0:
                    calc.save_state(state)
                else:
                    try:
                        calc.load_state(state)
                    except AgentError:
                        pass
                    else:
                        raise RuntimeError("accepted another model's snapshot")
                status = calc.run(23_800_000)
                check(
                    status["profile"] == model
                    and status["panel_writes"] == 798720
                    and not status["illegal"]
                    and not status["exceptions"],
                    "reset and LCD transfers",
                )
                ppm = calc.capture("ppm")
                check(hashlib.sha256(ppm).hexdigest() == SPLASH, "original RGB565 splash")
                check(calc.capture("raw") == ppm.split(b"\n", 3)[3], "raw RGB frame")
                check(
                    calc.capture()[16:26] == bytes.fromhex("00000140000002100802"), "PNG truecolor"
                )
                calc.call("touch.down", {"x": 319, "y": 527})
                calc.call("touch.move", {"x": 0, "y": 0})
                calc.call("touch.up", {})
                try:
                    calc.touch(320, 527)
                except AgentError:
                    pass
                else:
                    raise RuntimeError("panel overflow accepted")
                print(model, identity["os_version"], SPLASH, flush=True)
        if len(sys.argv) > 3:
            screen = Path(tmp) / "window.png"
            subprocess.run(
                [sys.argv[3], "--self-test-classpad", image, screen], check=True, timeout=360
            )
            check(screen.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"), "Qt image")


if __name__ == "__main__":
    main()
