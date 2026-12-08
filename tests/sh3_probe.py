#!/usr/bin/env python3
"""Exercise the explicit, read-only SH3 research command with synthetic flash."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import cast


def require(condition: bool, message: str) -> None:
    if not condition:
        raise RuntimeError(message)


def main() -> None:
    exe = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="emu98-sh3-") as directory:
        rom = Path(directory) / "synthetic.bin"
        frame = Path(directory) / "frame.raw"
        image = bytearray(b"\xff" * (4 * 1024 * 1024))
        image[:8] = bytes.fromhex("e0027003affe0009")
        rom.write_bytes(image)
        args = [str(exe), "--sh3-probe", str(rom), "--steps", "8", "--clocks-per-step", "4"]
        result = subprocess.run(
            [*args, "--frame", str(frame)], capture_output=True, text=True, timeout=10
        )
        require(result.returncode == 0, result.stderr)
        state = cast(dict[str, object], json.loads(result.stdout))
        require(state["experimental"] is True and state["stop"] == "budget", "Probe classification")
        require(
            state["steps"] == 8 and state["clocks"] == 32 and state["illegal"] == 0, "Probe budget"
        )
        require(state["rom_sha256"] == hashlib.sha256(image).hexdigest(), "Probe image identity")
        require(state["flash_unchanged"] is True and rom.read_bytes() == image, "Read-only input")
        require(frame.read_bytes() == bytes(1024), "Blank LCD viewport")
        require(state["peripheral_hz"] == 0 and state["rtc_r64cnt"] == 0, "Unclocked RTC default")
        result = subprocess.run(
            [*args, "--peripheral-hz", "256", "--trace-depth", "3"],
            capture_output=True,
            text=True,
            timeout=10,
        )
        require(result.returncode == 0, result.stderr)
        state = cast(dict[str, object], json.loads(result.stdout))
        trace = cast(list[dict[str, object]], state["trace"])
        require(state["peripheral_hz"] == 256 and state["rtc_r64cnt"] == 16, "Explicit RTC rate")
        require([point["step"] for point in trace] == [5, 6, 7], "Ordered bounded trace")
        require(trace[-1]["pc"] == state["last_pc"], "Trace last attempted PC")
        for flag, value in (("--peripheral-hz", "255"), ("--trace-depth", "4097")):
            result = subprocess.run(
                [*args, flag, value], capture_output=True, text=True, timeout=10
            )
            require(result.returncode == 2, f"Invalid {flag} rejected")
        result = subprocess.run(
            [*args, "--frame", str(frame)], capture_output=True, text=True, timeout=10
        )
        require(result.returncode == 2 and frame.read_bytes() == bytes(1024), "No overwrite")
        image[:2] = bytes.fromhex("f000")  # Unsupported FPU instruction.
        rom.write_bytes(image)
        result = subprocess.run(args, capture_output=True, text=True, timeout=10)
        state = cast(dict[str, object], json.loads(result.stdout))
        require(result.returncode == 1 and state["stop"] == "fault", "Illegal instruction stop")
        require(state["last_pc"] == 0xA0000000 and state["illegal"] == 1, "Fault location")
        result = subprocess.run(
            [*args, "--key", "12,0"], capture_output=True, text=True, timeout=10
        )
        require(result.returncode == 2, "Invalid matrix coordinates rejected")
        # MOV.L @(disp,PC),R1; MOV.B @R1,R0; literal = unmapped board register.
        image[:8] = bytes.fromhex("d1006010a4000020")
        rom.write_bytes(image)
        result = subprocess.run(
            [*args, "--trace-depth", "16"], capture_output=True, text=True, timeout=10
        )
        state = cast(dict[str, object], json.loads(result.stdout))
        trace = cast(list[dict[str, object]], state["trace"])
        require(result.returncode == 1 and state["last_pc"] == 0xA0000002, "MMIO fault PC")
        require(len(trace) == 2 and trace[-1]["pc"] == 0xA0000002, "Faulting attempt traced")
        require("0xa4000020" in str(state["fault"]), "Unsupported bus address reported")
        # Two keyed MOV.W writes arm watchdog-reset mode with a near-overflow count.
        program = bytes.fromhex("d002d1032101d003d103210100005affffffff840000a5c0ffffff86")
        image[: len(program)] = program
        rom.write_bytes(image)
        result = subprocess.run(args, capture_output=True, text=True, timeout=10)
        state = cast(dict[str, object], json.loads(result.stdout))
        require(result.returncode == 1 and state["last_pc"] == 0xA000000A, "WDT reset boundary")
        require(state["wdt_control"] == 0xD0 and state["wdt_counter"] == 0, "WDT overflow state")
        require("requested power-on reset" in str(state["fault"]), "WDT reset class reported")
        require(
            state["flash_unchanged"] is True and rom.read_bytes() == image, "Reset probe safety"
        )
        print("SH3 research CLI tests passed")


if __name__ == "__main__":
    main()
