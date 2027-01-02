#!/usr/bin/env python3
"""Opt-in, pixel-exact regression against an owned, separately supplied flash dump."""

import argparse
import hashlib
import sys
import time
from pathlib import Path
from typing import cast

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "python"))
from emu98_agent import Calculator

EXPECTED_ROM = "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac"
FRAMES = {
    "00-menu.raw": "1b22de68af3abd7b9efad88ed68104c18c0eeff2db06aeb63495e5318e4c1133",
    "05-result.raw": "7e8f86f0e8727b107f12d44c5b40e8313344c2166618db06ced7e6b53d0b9998",
    "15-system.raw": "7e7cac6b848623cb45c3d662058d563afefa33ada5d6401239fc0b2b118f5ad6",
    "16-version.raw": "e96afac04b780a7442a2d2e598dfa9bbd341f6c96281a9cc5b7979a52d4e3c43",
    "18-lang.raw": "44735363c2c92e644c6fe94d7d4ed88052f4714edbcdb2a504c1c4a399b39fb5",
    "26-storage.raw": "e16863571459c546d8f7070815a990b8df67207f7bf807b54fce5b8b9a703098",
    "33-roadstar.raw": "ad1e4ec55bab5f0731918162157d9770ab89d3fa5877c62c3180e2dc6865e286",
}


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise RuntimeError(message)


def object_record(value: object) -> dict[str, object]:
    if not isinstance(value, dict) or not all(isinstance(key, str) for key in value):
        raise RuntimeError("Expected a JSON object")
    return cast(dict[str, object], value)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--rom", required=True, type=Path)
    parser.add_argument("--nor-timed", action="store_true")
    args = parser.parse_args()
    rom = Path(args.rom).resolve()
    exe = Path(args.exe).resolve()
    if sha(rom) != EXPECTED_ROM:
        parser.error("Supply the privately owned, verified 2.05 flash baseline.")

    with Calculator(rom, executable=exe, timed_nor=args.nor_timed, timeout=120) as calc:
        start = time.perf_counter()
        actual: dict[str, str] = {}
        calc.run(40_000_000)
        actual["00-menu.raw"] = hashlib.sha256(calc.capture("raw")).hexdigest()
        calc.queue_tap("EXE")
        calc.run(12_000_000)
        calc.queue_tap("2")
        calc.run(12_000_000)
        calc.queue_tap("+")
        calc.run(12_000_000)
        calc.queue_tap("3")
        calc.run(12_000_000)
        calc.queue_tap("EXE")
        calc.run(12_000_000)
        actual["05-result.raw"] = hashlib.sha256(calc.capture("raw")).hexdigest()
        calc.queue_tap("MENU")
        calc.run(12_000_000)
        calc.queue_tap("DOWN")
        calc.run(12_000_000)
        calc.queue_tap("DOWN")
        calc.run(12_000_000)
        calc.queue_tap("DOWN")
        calc.run(12_000_000)
        calc.queue_tap("RIGHT")
        calc.run(12_000_000)
        calc.queue_tap("EXE")
        calc.run(12_000_000)
        calc.queue_tap("MENU")
        calc.run(12_000_000)
        calc.queue_tap("RIGHT")
        calc.run(12_000_000)
        calc.queue_tap("RIGHT")
        calc.run(12_000_000)
        calc.queue_tap("EXE")
        calc.run(12_000_000)
        actual["15-system.raw"] = hashlib.sha256(calc.capture("raw")).hexdigest()
        calc.queue_tap("F4")
        calc.run(12_000_000)
        actual["16-version.raw"] = hashlib.sha256(calc.capture("raw")).hexdigest()
        calc.queue_tap("EXIT")
        calc.run(12_000_000)
        calc.queue_tap("F3")
        calc.run(12_000_000)
        actual["18-lang.raw"] = hashlib.sha256(calc.capture("raw")).hexdigest()
        calc.queue_tap("EXIT")
        calc.run(12_000_000)
        calc.queue_tap("MENU")
        calc.run(12_000_000)
        calc.queue_tap("DOWN")
        calc.run(12_000_000)
        calc.queue_tap("LEFT")
        calc.run(12_000_000)
        calc.queue_tap("LEFT")
        calc.run(12_000_000)
        calc.queue_tap("LEFT")
        calc.run(12_000_000)
        calc.queue_tap("EXE")
        calc.run(12_000_000)
        calc.queue_tap("F2")
        calc.run(12_000_000)
        actual["26-storage.raw"] = hashlib.sha256(calc.capture("raw")).hexdigest()
        calc.queue_tap("EXIT")
        calc.run(12_000_000)
        calc.queue_tap("MENU")
        calc.run(12_000_000)
        calc.queue_tap("LEFT")
        calc.run(12_000_000)
        calc.queue_tap("LEFT")
        calc.run(12_000_000)
        calc.queue_tap("DOWN")
        calc.run(12_000_000)
        calc.queue_tap("EXE")
        calc.run(12_000_000)
        calc.run(50_000_000)
        calc.run(50_000_000)
        calc.run(20_000_000)
        actual["33-roadstar.raw"] = hashlib.sha256(calc.capture("raw")).hexdigest()
        status = calc.status()
        require(status["cycles"] == 544_000_000, "Unexpected cycle count")
        require(status["illegal"] == 0, "Unexpected illegal instruction")
        if args.nor_timed:
            nor = object_record(status["nor"])
            require(nor["program_words"] == 2, "Expected both timed NOR program operations")
            require(nor["rejected_commands"] == 0, "Unexpected timed NOR command rejection")
            require(not nor["busy"] and nor["mode"] == "array", "Timed NOR left busy")
        else:
            require(status.get("nor") is None, "Unexpected timed NOR state")
        for name, expected in FRAMES.items():
            print(f"{name}: {'PASS' if actual[name] == expected else 'FAIL'} {actual[name]}")
        require(actual == FRAMES, "LCD regression")
        require(sha(rom) == EXPECTED_ROM, "Input flash modified")
        print(
            f"{len(FRAMES)}/{len(FRAMES)} supported pixel-exact frames; "
            f"{time.perf_counter() - start:.3f} s wall; input unchanged"
        )


if __name__ == "__main__":
    main()
