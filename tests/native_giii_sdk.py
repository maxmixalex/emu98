"""Native 3.50 or 3.71 startup and deterministic SDK/CLI handoff without bundled firmware."""

import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

from emu98_agent import Calculator

# Graph 35+E II 3.71 CALCUL shows SUPP over F1. Keep an exact oracle for each app.
CALCUL_OS = "c098a8cc8329218adb06709b71895a726689e305d0f99fc2873c56d42f8bcea2"
CALCUL = "bf33992707f97c50a5020f8196c98a6e8064aae6ca21c60c2731bcade5afd90c"
CALCULATION = "d6ece9b02185af5fa8b0b2bd51446ed50c9124a08c79cccb47fb39a262012243"


def run(cli: Path, rom: Path, folder: Path) -> None:
    original = rom.read_bytes()
    digest = hashlib.sha256(original).digest()
    os_hash = hashlib.sha256(original[0x10000:0x3B0000]).hexdigest()
    expected = CALCUL if os_hash == CALCUL_OS else CALCULATION
    menu = folder / "menu.state"
    result = folder / "calculation.state"
    restored = folder / "restored.state"
    with Calculator(rom, executable=cli, timeout=120) as calc:
        board = calc.info()["board_code"]
        assert board in ("835A", "837A", "838A")
        assert calc.boot()["cycles"] == 200_000_000
        diagnostic = calc.capture("raw")
        calc.queue_tap("EXIT")
        for cycles in (50_000_000, 50_000_000, 20_000_000):
            calc.run(cycles)
        initial = calc.capture("raw")
        assert initial != diagnostic
        calc.save_state(menu)
        for key in ("1", "2", "+", "3", "EXE"):
            calc.queue_tap(key)
            calc.run(30_000_000)
        status = calc.run(30_000_000)
        assert status["cycles"] == 500_000_000
        assert status["exceptions"] == status["illegal"] == 0 and status["unknown_mmio"] == {}
        assert hashlib.sha256(calc.capture("pbm")).hexdigest() == expected
        calc.save_state(result)
        calc.queue_tap("MENU")
        calc.run(30_000_000)
        assert calc.capture("raw") == initial
    args = [str(cli), "--research-giii", str(rom), "--load-state", str(menu)]
    for key in ("1", "2", "+", "3", "EXE"):
        args += ["--key", key, "--cycles", "60000000" if key == "EXE" else "30000000"]
    subprocess.run(
        [*args, "--save-state", str(restored)], check=True, timeout=120, capture_output=True
    )
    assert restored.read_bytes() == result.read_bytes()
    assert hashlib.sha256(rom.read_bytes()).digest() == digest
    print(f"PASS {board} SDK boot, calculation, menu return and cross-process CLI state")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="emu98-giii-sdk-") as work:
        run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(work))
