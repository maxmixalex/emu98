"""Opt-in SH7291 negative-path display test. This is NOT a ClassPad boot ROM."""

import argparse
import hashlib
import subprocess
import tempfile
from pathlib import Path

PVOS_DIGEST = "225bcef8cddafc216dc78b813d9bcb8f8ee0a79ac76380cac7fa29a787b87ac1"
NO_BOOT_BLOCK = "6ba87de67add82e12a18f458f15ec14660c6cdb59952b33688123cf9971ba96b"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("pvos", type=Path)
    parser.add_argument("--save", type=Path, help="New directory for the three diagnostic PBMs")
    args = parser.parse_args()
    if hashlib.sha256(args.pvos.read_bytes()).hexdigest() != PVOS_DIGEST:
        raise ValueError("Expected the 3.06.4000 PVOS update region")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        # Test-only MOV #1,R0 / LDC R0,R6_BANK / MOV.W literal,R0 / RTS / NOP.
        # No machine selects this synthetic handoff or implements services by PC.
        fixture = root / "synthetic.bin"
        fixture.write_bytes(b"\xff" * 0x9F00 + bytes.fromhex("e00140ee9001000b00090200"))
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
            result = subprocess.check_output(
                [
                    *cmd,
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
                    "--nand-9873",
                    str(nand),
                    "--panel-pbm",
                    str(panel),
                ],
                text=True,
                timeout=90,
            )
            if (
                not all(
                    s in result.split()
                    for s in (
                        "stop=budget",
                        "executed=23000000",
                        "exceptions=0",
                        "illegal=0",
                        "interrupts=1",
                        "panel_writes=17600",
                    )
                )
                or hashlib.sha256(panel.read_bytes()).hexdigest() != NO_BOOT_BLOCK
            ):
                raise RuntimeError(f"Unexpected negative-path LCD: {result}")
            print(model, "synthetic handoff / blank NAND: No boot block", NO_BOOT_BLOCK)


if __name__ == "__main__":
    main()
