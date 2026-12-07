#!/usr/bin/env python3
"""Opt-in, pixel-exact regression against an owned, separately supplied flash dump."""

import argparse
import hashlib
import json
import subprocess
import tempfile
import time
from pathlib import Path
from typing import cast

EXPECTED_ROM = "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac"
FRAMES = {
    "00-menu.raw": "6f2ff20f393a3e2914a94b433a64e56b7f1e9ac7c397c959a45038b35dad2c77",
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

    with tempfile.TemporaryDirectory(prefix="emu98-regression-") as directory:
        start = time.perf_counter()
        result = subprocess.run(
            [
                str(exe),
                str(rom),
                *(["--nor-timed"] if args.nor_timed else []),
                "--replay",
                str(Path(__file__).with_name("baseline.replay").resolve()),
            ],
            cwd=directory,
            capture_output=True,
            text=True,
            timeout=120,
            check=False,
        )
        expected_frames = FRAMES
        records = [object_record(json.loads(line)) for line in result.stdout.splitlines()]
        if args.nor_timed:
            # The archived Go strict model rejects Roadstar at the same PC.
            require(result.returncode == 1, "Strict Roadstar outcome changed; inspect baseline")
            fault = object_record(json.loads(result.stderr.strip().splitlines()[-1]))
            state = object_record(fault["state"])
            nor = object_record(state["nor"])
            require(state["pc"] == "800554fe", "Unexpected strict Roadstar PC")
            require(
                "expected mapped aligned x16 command (offset=0 width=1 value=1)"
                in str(fault["fault"]),
                "Unexpected strict Roadstar fault",
            )
            require(nor["rejected_commands"] == 1, "Unexpected NOR rejection count")
            require(state["illegal"] == 0, "Unexpected illegal instruction")
            expected_frames = {k: v for k, v in FRAMES.items() if k != "33-roadstar.raw"}
            print(
                "Roadstar strict mode: KNOWN UNSUPPORTED (same rejection as Go); not counted as pass"
            )
        else:
            if result.returncode:
                raise RuntimeError(result.stderr)
            require(records[-1]["cycles"] == 529_000_000, "Unexpected cycle count")
            require(records[-1]["illegal"] == 0, "Unexpected illegal instruction")
        actual = {name: sha(Path(directory) / name) for name in expected_frames}
        for name, expected in expected_frames.items():
            print(f"{name}: {'PASS' if actual[name] == expected else 'FAIL'} {actual[name]}")
        require(actual == expected_frames, "LCD regression")
        require(sha(rom) == EXPECTED_ROM, "Input flash modified")
        print(
            f"{len(expected_frames)}/{len(expected_frames)} supported pixel-exact frames; "
            f"{time.perf_counter() - start:.3f} s wall; input unchanged"
        )


if __name__ == "__main__":
    main()
