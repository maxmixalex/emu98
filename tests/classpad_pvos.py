"""Opt-in SH7291 display and NAND tests. This is NOT a ClassPad boot ROM."""

import argparse
import hashlib
import subprocess
import tempfile
from pathlib import Path

PVOS_DIGEST = "225bcef8cddafc216dc78b813d9bcb8f8ee0a79ac76380cac7fa29a787b87ac1"
FIRST_FORMAT = "6b67439d31baae8ee5d98d7f09b55ad3ff937bfefcae35f2c3383046148aa6a1"
NO_BOOT_BLOCK = "6ba87de67add82e12a18f458f15ec14660c6cdb59952b33688123cf9971ba96b"


def run(
    cmd: list[str],
    handoff: list[str],
    source: Path,
    target: Path,
    cycles: int,
    irq: int,
    writes: int,
    digest: str,
    inputs: list[str],
) -> None:
    argv = cmd.copy()
    argv[8] = str(cycles)
    result = subprocess.check_output(
        [
            *argv,
            *handoff,
            *inputs,
            "--nand-9873",
            str(source),
            "--panel-pbm",
            str(target),
        ],
        text=True,
        timeout=120,
    )
    if (
        not all(
            s in result.split()
            for s in (
                "stop=budget",
                f"executed={cycles}",
                "exceptions=0",
                "illegal=0",
                f"interrupts={irq}",
                f"panel_writes={writes}",
            )
        )
        or hashlib.sha256(target.read_bytes()).hexdigest() != digest
    ):
        raise RuntimeError(f"Unexpected diagnostic LCD: {result}")
    print(cmd[2], "synthetic handoff", source.name, target.name, digest)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("pvos", type=Path)
    parser.add_argument("--save", type=Path, help="New directory for the diagnostic PBMs")
    args = parser.parse_args()
    if hashlib.sha256(args.pvos.read_bytes()).hexdigest() != PVOS_DIGEST:
        raise ValueError("Expected the 3.06.4000 PVOS update region")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        # Test-only MOV #1,R0 / LDC R0,R6_BANK / MOV.W literal,R0 / RTS / NOP.
        # No machine selects this synthetic handoff or implements services by PC.
        fixture = root / "synthetic.bin"
        fixture.write_bytes(b"\xff" * 0x9F00 + bytes.fromhex("e00140ee9001000b00090200"))
        with fixture.open("ab") as f:
            f.write(b"\xff" * (0x40000 - f.tell()))
        # Synthetic logical-to-physical identity map. PVOS samples the
        # big-endian block number in OOB bytes 8..9 and the mark at 10.
        region = args.pvos.read_bytes()
        mapped = root / "mapped.raw"
        with mapped.open("xb") as f:
            for page in range(16384):
                f.write(region[page * 512 : (page + 1) * 512])
                f.write(b"\xff" * 8 + (page // 32).to_bytes(2, "big") + b"\xff" * 6)
            f.write(b"\xff" * (528 * 16384))
        nand = root / "empty.raw"
        nand.write_bytes(b"\xff" * (32768 * 528))
        panels = args.save or root
        if args.save:
            panels.mkdir()
        for model in ("classpad-300", "classpad-300-plus", "classpad-330"):
            cmd = [
                str(args.probe.resolve()),
                "run-ram",
                model,
                str(args.pvos.resolve()),
                "0x8c024800",
                "0x8c024800",
                "0x0c000000",
                "0x1000000",
                "23000000",
                "--offset",
                "0x4a00",
                "--length",
                "0x7f5600",
                "--sp",
                "0x8cfff000",
                "--gpio",
                "H:0x7f:0x7f",
                "--sh7291-init",
            ]
            # Preserve the normal diagnostic: do not silently assume a boot service.
            bare = subprocess.run(cmd, text=True, capture_output=True, timeout=60, check=False)
            if not all(
                s in bare.stdout.split()
                for s in ("stop=bus", "access=fetch", "address=0xa0009f00", "executed=4714")
            ):
                raise RuntimeError(f"Unexpected bare handoff: {bare.stdout} {bare.stderr}")
            panel = panels / f"{model}.pbm"
            handoff = [
                "--boot-rom",
                str(fixture),
                "--entry-sr",
                "0x400000f0",
                "--rtc-hz",
                "30000000",
                "--gpio",
                "G:255:255",
                "--gpio",
                "J:255:0",
            ]

            run(cmd, handoff, nand, panel, 23000000, 1, 17600, NO_BOOT_BLOCK, [])
            inputs = ["--gpio", "D:255:255", "--gpio", "S:63:63"]
            for index, level in enumerate((0, 0, 900, 0)):
                inputs.extend(["--adc-level", f"{index}:{level}"])
            run(
                cmd,
                handoff,
                mapped,
                panels / f"{model}-format.pbm",
                45000000,
                2,
                22400,
                FIRST_FORMAT,
                inputs,
            )


if __name__ == "__main__":
    main()
