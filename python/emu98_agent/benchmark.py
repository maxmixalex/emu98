"""Reproducible host benchmark; model cycles are not retired instructions."""

import argparse
import json
import statistics
import tempfile
import time
from pathlib import Path

from emu98_agent import Calculator


def measure(
    executable: str, rom: Path, directory: Path, cycles: int, repetitions: int
) -> dict[str, object]:
    samples: list[dict[str, float]] = []
    for index in range(repetitions):
        start = time.perf_counter()
        with Calculator(rom, executable=executable) as calc:
            launched = time.perf_counter()
            status = calc.run(cycles)
            executed = time.perf_counter()
            if status["cycles"] != cycles or status["illegal"] != 0:
                raise RuntimeError("Benchmark workload did not complete cleanly")
            calc.capture("raw")
            captured = time.perf_counter()
            state = directory / f"sample-{index}.e98state"
            calc.save_state(state)
            saved = time.perf_counter()
            calc.load_state(state)
            restored = time.perf_counter()
            if calc.status() != status:
                raise RuntimeError("Benchmark restore differs")
            samples.append(
                {
                    "startup_ms": (launched - start) * 1000,
                    "run_ms": (executed - launched) * 1000,
                    "model_cycles_per_second": cycles / (executed - launched),
                    "capture_ms": (captured - executed) * 1000,
                    "snapshot_ms": (saved - captured) * 1000,
                    "restore_ms": (restored - saved) * 1000,
                    "snapshot_bytes": float(state.stat().st_size),
                }
            )
    return {
        "cycles": cycles,
        "repetitions": repetitions,
        "median": {key: statistics.median(sample[key] for sample in samples) for key in samples[0]},
        "samples": samples,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", default="emu98-cli")
    parser.add_argument("--rom", type=Path)
    parser.add_argument("--cycles", type=int, default=25_000_000)
    parser.add_argument("--repeat", type=int, choices=range(1, 11), default=3)
    args = parser.parse_args()
    if not 1 <= args.cycles <= 50_000_000:
        parser.error("Cycles must be in 1..50000000")
    with tempfile.TemporaryDirectory(prefix="emu98-benchmark-") as temporary:
        directory = Path(temporary)
        rom = args.rom
        if rom is None:
            rom = directory / "synthetic.bin"
            image = bytearray(b"\xff" * (4 * 1024 * 1024))
            # ADD #1,R0; BRA to ADD; NOP. No guest filesystem dependency.
            image[:6] = bytes.fromhex("7001affd0009")
            image[0x10000:0x10008] = b"CASIOWIN"
            rom.write_bytes(image)
        result = measure(args.exe, rom, directory, args.cycles, args.repeat)
        result["workload"] = "owned-rom" if args.rom else "synthetic-integer-loop"
        print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
