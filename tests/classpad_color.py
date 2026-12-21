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


MENU = "e20746fcfb39ba22a6fbd8cc29779ed30828c0a7c536cc7752b5a6ae41e29d77"
ANSWER = "42bf1fa63e67e318f4d234c011c24dcfda233641b93e5bbd501b8cc4a0771eda"


def check(ok: bool, what: str) -> None:
    if not ok:
        raise RuntimeError(what)


def connect_flash(calc: Calculator) -> None:
    calc.call("usb.connect", {"attached": True})
    for _ in range(2):
        calc.run(45_000_000)
    calc.touch(154, 220)
    for _ in range(5):
        if calc.run(38_000_000)["usb_ready"]:
            break
    check(
        calc.call("usb.enumerate", {}) == {"sectors": 49532, "sector_bytes": 512},
        "color USB Flash geometry",
    )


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
                check(calc.touch_height == 576 and calc.info()["panel_height"] == 576, "icon strip")
                calc.call("touch.move", {"x": 319, "y": 575})
                calc.call("touch.move", {"x": 0, "y": 0})
                calc.call("touch.up", {})
                for x, y in ((320, 527), (0, 576)):
                    try:
                        calc.touch(x, y)
                    except AgentError:
                        pass
                    else:
                        raise RuntimeError("panel overflow accepted")
                print(model, identity["os_version"], SPLASH, flush=True)
        with Calculator(image, executable=cli, model="fx-cg500", timeout=360) as calc:
            calc.call("machine.setup", {})
            check(hashlib.sha256(calc.capture("ppm")).hexdigest() == MENU, "native menu")
            flash = Path(tmp) / "formatted.bin"
            calc.call("flash.save", {"path": str(flash)})
            check(flash.stat().st_size == 64 * 1024 * 1024, "physical flash size")
            for x, expected in (
                (114, "75fc7e319d89e8769ac147085e77426de9e789d07b450b04d33b3f94d1b5f383"),
                (68, MENU),
                (23, "7a4bef8d5917f0ababc76063a0a4f4a8fd5b6e6cc9363a9321918b5ec417aaeb"),
                (297, MENU),
                (250, "f64160cebfa8e5cab6b09ab2bcaf0c82a08fe13dc079a1bbb794b405e0c0140b"),
                (250, MENU),
            ):
                calc.touch(x, 552)
                calc.run(50_000_000)
                check(hashlib.sha256(calc.capture("ppm")).hexdigest() == expected, f"icon at {x}")
            calc.touch(143, 72)
            calc.run(50_000_000)
            for key in ("2", "+", "3", "EXE"):
                calc.tap(key)
                calc.run(12_500_000)
            status = calc.run(36_000_000)
            check(not status["illegal"] and not status["exceptions"], "Main CPU")
            # Compare both the expression and the result. Skip the blinking caret.
            rows = calc.capture("raw")[70 * 960 : 122 * 960]
            check(hashlib.sha256(rows).hexdigest() == ANSWER, "Main 2+3=5")
        with Calculator(flash, executable=cli, model="fx-cp400+e", timeout=360) as calc:
            status = calc.setup_classpad()
            check(status["nor_erases"] == 0, "cold boot reformatted flash")
            check(hashlib.sha256(calc.capture("ppm")).hexdigest() == MENU, "cold boot menu")
            connect_flash(calc)
            src, dest = Path(tmp) / "E98TEST.TXT", Path(tmp) / "readback.txt"
            src.write_bytes((b"Emu98 ClassPad II USB Flash." + bytes(range(256))) * 17)
            calc.call("storage.list", {})
            calc.call("storage.import", {"paths": [str(src)]})
            calc.call("storage.export", {"guest_path": src.name, "path": str(dest)})
            check(src.read_bytes() == dest.read_bytes(), "ClassPad II FAT16 transfer")
            calc.call("usb.eject", {})
            calc.call("usb.connect", {"attached": False})
            check(not calc.run(40_000_000)["usb_attached"], "cable disconnect")
            for _ in range(2):
                calc.run(40_000_000)
            saved = Path(tmp) / "written.bin"
            calc.call("flash.save", {"path": str(saved)})
        with Calculator(saved, executable=cli, model="fx-cp400+e", timeout=360) as calc:
            status = calc.setup_classpad()
            check(status["cycles"] == 402_000_000, "unexpected repeat format")
            connect_flash(calc)
            reopened = Path(tmp) / "reopened.txt"
            calc.call("storage.export", {"guest_path": src.name, "path": str(reopened)})
            check(src.read_bytes() == reopened.read_bytes(), "FAT16 cold readback")
            calc.call("usb.eject", {})
            calc.call("usb.connect", {"attached": False})
        if len(sys.argv) > 3:
            screen = Path(tmp) / "window.png"
            for model in MODELS:
                subprocess.run(
                    [
                        sys.argv[3],
                        "--self-test-classpad",
                        image if model == MODELS[0] else flash,
                        screen,
                        model,
                    ],
                    check=True,
                    timeout=360,
                )
                check(screen.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"), "Qt image")
                screen.unlink()
            subprocess.run(
                [sys.argv[3], "--self-test-classpad-storage", flash, screen, MODELS[2]],
                check=True,
                timeout=360,
            )
            check(screen.is_file(), "Qt USB browser image")


if __name__ == "__main__":
    main()
