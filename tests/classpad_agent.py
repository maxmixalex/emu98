"""Opt-in ClassPad regression through the public Python and CLI interfaces."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from classpad_bw_boot import MENU_SHA256, SUM_SHA256
from emu98_agent import AgentError, Calculator
from emu98_agent.client import object_record


def check(condition: bool, label: str) -> None:
    if not condition:
        raise RuntimeError(label)


def check_files(calc: Calculator, root: Path) -> None:
    def catalog(directory: str = "/") -> dict[str, object]:
        return object_record(calc.call("storage.list", {"directory": directory}))

    initial = catalog()
    small = root / "OK.TXT"
    large = root / "MULTI.BIN"
    small.write_bytes(b"Emu98\n")
    large.write_bytes(bytes((7 * i + 13) % 256 for i in range(8291)))
    calc.call("storage.import", {"paths": [small, large]})
    after = catalog()
    check(
        int(str(initial["free_bytes"])) - int(str(after["free_bytes"])) == 4 * 4096,
        "Cluster allocation",
    )
    other = root / "OTHER.BIN"
    other.write_bytes(b"Rollback")
    before = root / "pre.e98state"
    rejected = root / "reject.e98state"
    calc.save_state(before)
    try:
        calc.call("storage.import", {"paths": [other, small]})
    except AgentError:
        pass
    else:
        raise RuntimeError("Accepted a duplicate guest name")
    calc.save_state(rejected)
    check(before.read_bytes() == rejected.read_bytes(), "Rollback including replay history")
    calc.call("storage.import", {"paths": [small], "directory": "AUTOIM~1"})
    check(
        catalog("autoim~1")["entries"]
        == [{"directory": "autoim~1", "name": "OK.TXT", "size": 6, "is_directory": False}],
        "Nested directory",
    )
    for guest, original in [("multi.bin", large), ("AUTOIM~1/OK.TXT", small)]:
        target = root / ("export " + original.name)
        calc.call("storage.export", {"guest_path": guest, "path": target})
        check(target.read_bytes() == original.read_bytes(), "ClassPad file contents")


def check_usb(exe: Path, flash: Path, root: Path) -> None:
    # Only the disposable in-memory medium is modified, and the original
    # sector is written back through the same SCSI command.
    with Calculator(flash, executable=exe, model="classpad-330-plus", timeout=360) as calc:
        calc.setup_classpad()
        calc.touch(34, 38)
        calc.run(29_600_000)
        calc.call("usb.connect", {"attached": True})
        calc.run(45_000_000)
        check(calc.status()["usb_attached"] is True, "Cable attach")
        check(
            hashlib.sha256(calc.capture("pbm")).hexdigest()
            == "b20eea0094140d2a4e71e382af5a6da0462635195a2e35391d28f93c256872f8",
            "Connection mode",
        )
        calc.touch(75, 104)
        calc.run(50_000_000)
        calc.run(5_000_000)
        check(calc.status()["usb_ready"] is True, "USB pull-up")
        geometry = object_record(calc.call("usb.enumerate", {}))
        check(geometry == {"sectors": 14065, "sector_bytes": 512}, "MBR volume bounds")

        def read(sector: int) -> str:
            data = object_record(calc.call("usb.read", {"sector": sector}))["hex"]
            if not isinstance(data, str) or len(data) != 1024:
                raise RuntimeError("Incomplete USB sector")
            return data

        check(read(0).endswith("55aa"), "MBR")
        check(bytes.fromhex(read(29))[3:11] == b"MSDOS5.0", "FAT boot sector")
        try:
            read(14065)
        except AgentError:
            pass
        else:
            raise RuntimeError("Accepted sector beyond volume")
        original = read(128)
        check(original == "ff" * 512, "Unused sector in the fresh fixture")
        payload = bytes(range(256)).hex() * 2
        calc.call("usb.write", {"sector": 128, "hex": payload})
        check(read(128) == payload, "WRITE(10) and READ(10)")
        state = root / "usb.e98state"
        calc.save_state(state)
        calc.call("usb.write", {"sector": 128, "hex": original})
        check(read(128) == original, "Restore sector")
        calc.load_state(state)
        check(read(128) == payload, "USB state replay")
        calc.call("usb.write", {"sector": 128, "hex": original})
        check_files(calc, root)
        calc.call("usb.eject", {})
        calc.run(50_000_000)
        calc.call("usb.connect", {"attached": False})
        final = calc.run(25_000_000)
        check(
            not final["usb_attached"]
            and not final["usb_ready"]
            and not final["illegal"]
            and not final["exceptions"],
            "Eject",
        )


def main() -> None:
    exe, image = (Path(arg).resolve() for arg in sys.argv[1:])
    identity = json.loads(subprocess.check_output([exe, "--identify", image]))
    check(identity["profile"] == "classpad-330-plus", "Identification")
    with (
        tempfile.TemporaryDirectory() as tmp,
        Calculator(image, executable=exe, model=identity["profile"], timeout=180) as calc,
    ):
        root = Path(tmp)
        info = calc.info()
        check(info["width"] == 160 and info["panel_height"] == 270, "Panel metadata")
        addr: dict[str, object] = {"address": 0xA0000000}
        calc.call("debug.breakpoint.add", addr)
        check(calc.run(20)["cycles"] == 0, "Reset breakpoint")
        calc.call("debug.breakpoint.clear", {})
        state = root / "reset.e98state"
        calc.save_state(state)
        calc.call("machine.step", {})
        check(calc.status()["cycles"] == 1, "Step")
        calc.load_state(state)
        check(calc.status()["cycles"] == 0, "Restore")
        calc.call("keyboard.down", {"key": "2"})
        calc.call("touch.down", {"x": 0, "y": 269})
        held = root / "held.e98state"
        calc.save_state(held)
        calc.call("keyboard.release_all", {})
        check(calc.status()["held_keys"] == [] and not calc.status()["pen_down"], "Release")
        calc.load_state(held)
        check(
            calc.status()["held_keys"] == ["2"] and calc.status()["pen_down"] is True, "Held inputs"
        )
        calc.load_state(state)
        original = state.read_bytes()
        state.write_bytes(original[:-1] + b"?")
        try:
            calc.load_state(state)
        except AgentError:
            pass
        else:
            raise RuntimeError("Invalid state accepted")
        check(calc.status()["cycles"] == 0, "Atomic restore")
        check(
            len(str(object_record(calc.call("memory.read", addr | {"count": 4}))["hex"])) == 8,
            "Read",
        )
        check(
            "rows" in object_record(calc.call("debug.disassemble", addr | {"count": 2})),
            "Disassembly",
        )
        calc.call("machine.setup", {})
        check(hashlib.sha256(calc.capture("pbm")).hexdigest() == MENU_SHA256, "Menu")
        calc.call("flash.save", {"path": root / "formatted.bin"})
        check((root / "formatted.bin").stat().st_size == 0x2000000, "Flash export")
        for x, y, delay in [
            (34, 38, 29600000),
            (12, 254, 9600000),
            (45, 138, 14600000),
            (110, 195, 0),
            (140, 195, 0),
            (124, 195, 0),
            (148, 221, 7400000),
        ]:
            calc.touch(x, y)
            if delay:
                calc.run(delay)
        check(hashlib.sha256(calc.capture("pbm")).hexdigest() == SUM_SHA256, "2+3")
        check(calc.capture()[16:24] == bytes.fromhex("000000a0000000f0"), "PNG dimensions")
        frame = object_record(calc.call("display.capture", {"format": "raw"}))
        check(frame["height"] == 240 and len(str(frame["data"])) == 6400, "Frame")
        calc.call("touch.down", {"x": 1, "y": 1})
        calc.call("touch.move", {"x": 159, "y": 269})
        check(calc.status()["pen_down"] is True, "Drag")
        calc.call("touch.up", {})
        final = calc.status()
        check(not final["pen_down"] and not final["exceptions"] and not final["illegal"], "CPU")
        print(final, flush=True)
        calc.call("machine.restart", {})
        calc.run(50000000)
        check(calc.status()["nor_erases"] == 0, "Cold restart reformatted flash")
        check_usb(exe, root / "formatted.bin", root)

    requests = [
        {"id": 1, "method": "protocol.describe"},
        {"id": 2, "method": "touch.down", "params": {"x": 12, "y": 254}},
        {"id": 3, "method": "machine.status"},
        {"id": 4, "method": "touch.up"},
        {"id": 5, "method": "keyboard.tap", "params": {"key": "INVALID"}},
        {"id": 6, "method": "machine.status"},
    ]
    answers = subprocess.run(
        [
            sys.executable,
            "-m",
            "emu98_agent",
            "--exe",
            exe,
            "--rom",
            image,
            "--model",
            "classpad-330-plus",
        ],
        input="".join(json.dumps(row) + "\n" for row in requests),
        text=True,
        capture_output=True,
        check=True,
        timeout=120,
    )
    replies = [json.loads(line) for line in answers.stdout.splitlines()]
    check([reply["id"] for reply in replies] == list(range(1, 7)), "JSON Lines correlation")
    check(
        {"touch.tap", "storage.list", "storage.import", "storage.export"}.issubset(
            replies[0]["result"]["methods"]
        ),
        "Capability discovery",
    )
    check(
        replies[2]["result"]["pen_down"] is True and replies[5]["result"]["pen_down"] is False,
        "JSON Lines pen",
    )
    check(replies[4]["error"]["code"] == "request_error", "Invalid key")
    with tempfile.TemporaryDirectory() as tmp:
        arithmetic = Path(__file__).resolve().with_name("classpad_calculate.txt")
        replay = Path(tmp) / "power.txt"
        replay.write_text(
            arithmetic.read_text(encoding="ascii")
            + """
tap ON/OFF
wait 300000000
shot off.pbm
tap ON/OFF
wait 200000000
shot resume.pbm
tap 7
tap *
tap 6
tap EXE
wait 7400000
shot product.pbm
tap ON/OFF
wait 300000000
shot off2.pbm
tap ON/OFF
wait 200000000
shot resume2.pbm
status
""",
            encoding="ascii",
        )
        completed = subprocess.run(
            [exe, image, "--replay", replay],
            cwd=tmp,
            check=True,
            capture_output=True,
            text=True,
            timeout=480,
        )
        state_after = json.loads(completed.stdout.splitlines()[-1])
        check(not state_after["exceptions"] and not state_after["illegal"], "KEYSC calculation")
        check(
            hashlib.sha256((Path(tmp) / "classpad-answer.pbm").read_bytes()).hexdigest()
            == "1c475272a2f8fb32d4e02ea52c172f3b932aae61321032a90a544be38bac697c",
            "Physical 2+3",
        )
        for name, expected in [
            ("off", "4f61e2c21d333a70dcef8504c8d7962d1a78e0cf675f71076ed50e73509a2e36"),
            ("product", "49a92eaacf8c86580c35476d1bba2fff65890b83d392700abef40f4ff55b55d4"),
        ]:
            check(
                hashlib.sha256((Path(tmp) / f"{name}.pbm").read_bytes()).hexdigest() == expected,
                name,
            )
        for before, after in [
            ("classpad-answer", "resume"),
            ("off", "off2"),
            ("product", "resume2"),
        ]:
            check(
                (Path(tmp) / f"{before}.pbm").read_bytes()
                == (Path(tmp) / f"{after}.pbm").read_bytes(),
                after,
            )


if __name__ == "__main__":
    main()
