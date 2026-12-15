"""Opt-in regression using an independently extracted CP330+ 3.10.7000 region."""

import argparse
import subprocess
import tempfile
from hashlib import sha256
from pathlib import Path

IMAGE_SHA256 = "bf54256d1a578490d7c30992d39534170f1568bc504cac8c98b7662ec863fc51"
SPLASH_SHA256 = "dfdf1a799065ad9f20e9cdb0d11a0232e95fbd9fb9515e06af275c624deb2d3d"
FORMAT_SHA256 = "ef247c8a3e2d82686b6764f1475c531fc4f16e23d7ada7e6823454dc7c735ef9"
CONTRAST_SHA256 = "ad1b96c73dd8141ee59b8d993472b9d60c3f0a483584c01405a7d1d00a44131e"
MENU_SHA256 = "1ee8e589da404d2dbd22ab595820e6a91ab815c8e2a7631705277db44ec97338"
SUM_SHA256 = "38713b4fef9cfa082a6b752186035731238a4498e002b36bb9404aa066d42809"
MAIN_SHA256 = "37d4a372f48afad40a93a28eeee63f975cb2cd7c2640371b37e572ee36cee9c4"


# Menu tap and expected screen. The lower page requires one scroll.
APPS = {
    "main": (34, 38, "37d4a372f48afad40a93a28eeee63f975cb2cd7c2640371b37e572ee36cee9c4"),
    "eactivity": (112, 38, "9d38b7cc5227394f781b9622046a25a14935359212959ccbc631060ed2d9f52c"),
    "statistics": (34, 78, "8f81ec7a6569ef8cf869b3b83cdd2dc284119d3eeb5649684b6c4ff61fcc4a1f"),
    "spreadsheet": (112, 78, "95a0dd392d129379f531956c25879e3dc03a030f557a05371e0a4944eee49ed1"),
    "graph-table": (34, 121, "b475644e1802f2d19d4053b8b2fdbbe965e56ea244a8ff08ff15f42651c5663d"),
    "graph-3d": (112, 121, "62968b7c3939203490492a7d1c79474437c12bed9b5cc2993ab688ea2a8aa7f5"),
    "geometry": (34, 161, "858d7c923fe5740e2e211aea7ed8595684ee59cfd560053ec5eabb1ad72bfe34"),
    "conics": (112, 161, "0a3424a44dbaa7926e4621cb433d5f2a193b0a90e2d4ae97488490c338f05935"),
    "differential": (34, 205, "0100520659a7f9cf6461d2faca13e9c3c97a4715c177dd901def400b04b14220"),
    "numeric-solver": (
        112,
        205,
        "92549b43d6f727ee4fb632a04c686b1e4e4c38501d94331277e89297819d53c6",
    ),
    "sequence": (34, 78, "40f94c9ad8ff52c3d088795bb729651d9287c895d0b8403a88736dbe2306d703"),
    "financial": (112, 78, "31e64486e97076b13e330120b3e1be353f386fa146ab1f5be2c39e2b71304abf"),
    "program": (34, 121, "11997053e14bf939587df9ab6a62e20cdbb9617a72d40fa4db849b0eeff2aa82"),
    "presentation": (112, 121, "5670074805fc9e903acb1938092d04dcd1e107e02a580a04310086fa6491df02"),
    "econ-ea200": (34, 161, "b221d1bb9cf422af2c56fba5493ca270310e3bc5c02655a1d5c2f31b015e576e"),
    "communication": (112, 161, "baeaccf98eb1ceaac7819c8b9d7c24e40ae8cf6b10ea735067afc3a69b67ae5d"),
    "system": (34, 205, "9a6660e92eed18648ebe1a243dfe2f032437ba950bd520af684502d839ef4453"),
}


def tap(options: list[str], cycle: int, x: int, y: int) -> None:
    # Test fixture only. Leave 10% rail margins on a trial 160x270 digitizer.
    pos = f"{6554 + x * 52427 // 159}:{6554 + y * 52427 // 269}"
    options.extend(["--contact", f"{cycle}:{pos}:1", "--contact", f"{cycle + 3_600_000}:{pos}:0"])


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("image", type=Path)
    parser.add_argument("--save", type=Path, help="write a new PBM after verification")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--splash", action="store_true", help="check the initial splash (default)")
    mode.add_argument("--storage", action="store_true", help="check the formatting screen")
    mode.add_argument(
        "--calibrate", action="store_true", help="tap all four crosses and check Contrast"
    )
    mode.add_argument("--menu", action="store_true", help="complete first-run setup")
    mode.add_argument("--main", action="store_true", help="open Main through the application menu")
    mode.add_argument("--app", choices=APPS, help="open a menu application from a cold start")
    mode.add_argument("--calculate", action="store_true", help="enter 2+3 on the soft keyboard")
    args = parser.parse_args()
    lower = args.app in {
        "sequence",
        "financial",
        "program",
        "presentation",
        "econ-ea200",
        "communication",
        "system",
    }
    through_menu = args.menu or args.main or args.app or args.calculate
    if (
        args.image.stat().st_size != 0xD60000
        or sha256(args.image.read_bytes()).hexdigest() != IMAGE_SHA256
    ):
        parser.error("expected the verified 3.10.7000 RCDATA 3070 region")
    steps = "100000000" if args.storage else "22571523"
    if args.calibrate:
        steps = "667100000"
    elif args.menu:
        steps = "875100000"
    elif args.main:
        steps = "913700000"
    elif args.calculate:
        steps = "999300000"
    elif args.app:
        steps = "967300000" if lower else "993700000" if args.app == "eactivity" else "913700000"
    command = [
        str(args.probe.resolve()),
        "run",
        "classpad-330-plus",
        str(args.image),
        "0",
        "0xa0000000",
        "0x08000000",
        "0x1000000",
        steps,
        "--sh7305-reset",
        "--pll-seed",
        "0x5000",
        "--frq-seed",
        "0",
        "--sh7724-pfc",
        "--pull-seed",
        "0",
        "--rtc-hz",
        "30000000",
        "--sh7305-boot",
        "14745600",
        "--nor-x16",
        "--erased-to",
        "0x2000000",
    ]
    expected = FORMAT_SHA256 if args.storage else SPLASH_SHA256
    required = {
        "stop": "budget",
        "executed": steps,
        "exceptions": "0",
        "illegal": "0",
        "interrupts": "5" if args.storage else "0",
        "nor_programs": "27" if args.storage else "0",
        "panel_writes": "55684" if args.storage else "24962",
    }
    levels: tuple[int, ...] = (0, 255)
    if args.calibrate or through_menu:
        levels = (255,)
        expected = CONTRAST_SHA256
        required.update(stop="sleep", interrupts="154", nor_erases="80", panel_writes="204250")
        required["nor_programs"] = "9106"
        command.extend(
            [
                "--s29gl256p",
                "--gpio",
                "U:255:255",
                "--gpio",
                "Q:255:255",
                "--gpio",
                "L:255:255",
                "--adc-level",
                "0:0",
                "--adc-level",
                "1:0",
                "--adc-level",
                "2:453",
                "--adc-level",
                "3:0",
                "--cp330-pen",
                "--follow-sleep",
            ]
        )
        for i, (x, y) in enumerate(((19, 11), (148, 29), (11, 210), (140, 228))):
            tap(command, 516_500_000 + i * 9_000_000, x, y)
        if through_menu:
            # Contrast, English, QWERTY, alkaline, battery confirmation.
            expected = MENU_SHA256
            required.update(interrupts="271", panel_writes="351202")
            for cycle, x, y in (
                (667_100_000, 55, 119),
                (695_700_000, 55, 169),
                (724_300_000, 55, 123),
                (762_900_000, 79, 119),
                (811_500_000, 55, 169),
            ):
                tap(command, cycle, x, y)
        if args.main:
            expected = MAIN_SHA256
            required.update(interrupts="296", panel_writes="419194")
            tap(command, 875_100_000, 24, 42)
        elif args.calculate:
            expected = SUM_SHA256
            required.update(interrupts="396", panel_writes="557602")
            # Main, lower touch strip, Keyboard, 2, +, 3, EXE.
            for cycle, x, y in (
                (875_100_000, 34, 38),
                (913_700_000, 12, 254),
                (932_300_000, 45, 138),
                (955_900_000, 110, 195),
                (964_900_000, 140, 195),
                (973_900_000, 124, 195),
                (982_900_000, 148, 221),
            ):
                tap(command, cycle, x, y)
        elif args.app:
            x, y, expected = APPS[args.app]
            if lower:
                tap(command, 875_100_000, 155, 216)
            tap(command, 908_700_000 if lower else 875_100_000, x, y)
            for counter in ("interrupts", "nor_programs", "nor_erases", "panel_writes"):
                del required[counter]
    with tempfile.TemporaryDirectory() as tmp:
        for level in levels:
            path = Path(tmp) / f"panel-{level}.pbm"
            options = ["--gpio", f"R:255:{level}", "--panel-pbm", str(path)]
            if args.storage:
                options.extend(["--s29gl256p", "--gpio", f"U:255:{level}"])
            result = subprocess.run(
                command + options,
                text=True,
                capture_output=True,
                timeout=180,
                check=False,
            )
            print(result.stdout, end="")
            fields = dict(item.split("=", 1) for item in result.stdout.split() if "=" in item)
            if result.returncode or any(fields.get(k) != v for k, v in required.items()):
                raise SystemExit(result.stderr or "unexpected 330 Plus boot state")
            frame = path.read_bytes()
            if sha256(frame).hexdigest() != expected:
                raise SystemExit("330 Plus panel pixels differ")
        if args.save:
            with args.save.open("xb") as output:
                output.write(frame)
    print("Verified the 160x240 panel", expected)


if __name__ == "__main__":
    main()
