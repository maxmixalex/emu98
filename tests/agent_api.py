"""Public JSON Lines / SDK smoke tests on a synthetic flash image."""

import argparse
import base64
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from emu98_agent import AgentError, Calculator
from emu98_agent.client import object_record


def require(value: bool, message: str) -> None:
    if not value:
        raise RuntimeError(message)


def verify(exe: Path, rom: Path) -> None:
    with Calculator(rom, executable=exe) as calc:
        initial = calc.status()
        require(calc.info()["id"] == "gii-sh4a-experimental", "Profile")
        calc.call(
            "debug.breakpoint.condition.add", {"address": 0xA0000000, "expression": "R0 != 0"}
        )
        calc.call(
            "debug.breakpoint.condition.add",
            {"address": 0xA0000004, "expression": "R0 & 0xff == 5"},
        )
        require(calc.run(10)["cycles"] == 2, "Native conditional breakpoint")
        require(
            calc.call("debug.breakpoint.condition.list", {})
            == {
                "conditions": [
                    {"address": 0xA0000000, "expression": "R0 != 0x0"},
                    {"address": 0xA0000004, "expression": "R0 & 0xff == 0x5"},
                ]
            },
            "Conditional breakpoint list",
        )
        calc.call("machine.step", {})
        require(calc.status()["cycles"] == 3, "Step past conditional breakpoint")
        for expression in ("R0 == 5\nwait 100", "M8@0xa44b0000 == 0", "R0 & 0 == 0"):
            try:
                calc.call(
                    "debug.breakpoint.condition.add",
                    {"address": 0xA0000004, "expression": expression},
                )
            except AgentError:
                pass
            else:
                raise RuntimeError("Expected invalid conditional breakpoint refusal")
        calc.call("debug.breakpoint.condition.remove", {"address": 0xA0000004})
        calc.call("debug.breakpoint.condition.clear", {})
        require(calc.call("debug.breakpoint.condition.list", {}) == {"conditions": []}, "Clear")
        require(calc.call("machine.restart", {}) == initial, "Restart after conditional test")
        calc.call("debug.freeze.set", {"target": "R0", "value": 0x2A})
        calc.call("debug.freeze.set", {"target": "M16@0x88001000", "value": 0x1234})
        registers = calc.run(10)["registers"]
        require(isinstance(registers, list) and registers[0] == 42, "Frozen CPU register")
        require(
            calc.call("debug.freeze.list", {})
            == {
                "freezes": [
                    {"target": "R0", "value": 42},
                    {"target": "M16@0x88001000", "value": 0x1234},
                ]
            },
            "Freeze list through native transport",
        )
        require(
            calc.call("memory.read", {"address": 0x88001000, "count": 2}) == {"hex": "1234"},
            "Frozen memory",
        )
        calc.call("debug.freeze.remove", {"index": 0})
        calc.call("debug.freeze.clear", {})
        require(calc.call("debug.freeze.list", {}) == {"freezes": []}, "Clear freezes")
        calc.call("debug.port.write", {"address": 0xA405013A, "width": 1, "value": 0x3E})
        ports = object_record(calc.call("debug.port.list", {}))["ports"]
        require(
            isinstance(ports, list)
            and {"name": "PQDR", "address": 0xA405013A, "width": 1, "value": 0x3E} in ports,
            "Port catalog",
        )
        require(calc.call("machine.restart", {}) == initial, "Restart after freeze/port test")
        calc.call("debug.breakpoint.add", {"address": 0xA0000000})
        calc.call("debug.breakpoint.add", {"address": 0xA0000004})
        require(calc.run(10)["cycles"] == 0, "First breakpoint")
        calc.call("machine.step", {})
        require(calc.run(10)["cycles"] == 2, "Second breakpoint")
        require(
            calc.call("debug.breakpoint.list", {}) == {"addresses": [0xA0000000, 0xA0000004]},
            "Breakpoint set",
        )
        calc.call("debug.callstack.capture", {"enabled": True})
        require(
            calc.call("debug.callstack.list", {})
            == {"enabled": True, "discontinuities": 0, "dropped": 0, "frames": []},
            "Call stack capture through native transport",
        )
        calc.call("debug.callstack.clear", {})
        require(calc.call("debug.basic.scalars", {}) == {"variables": []}, "Unknown BASIC layout")
        require(calc.call("debug.basic.arrays", {}) == {"arrays": []}, "Unknown array catalog")
        require(calc.call("debug.basic.strings", {}) == {"strings": []}, "Unknown string catalog")
        require(calc.call("debug.basic.programs", {}) == {"programs": []}, "Unknown BASIC catalog")
        require(
            calc.call("debug.basic.state", {})
            == {
                "enabled": False,
                "next": False,
                "step": "resume",
                "lifecycle_supported": False,
                "completion": None,
                "location": None,
                "pending_statement": None,
                "frames": [],
                "breakpoints": [],
            },
            "BASIC debugger starts disabled",
        )
        calc.call("debug.basic.disable", {})
        calc.call("debug.basic.breakpoint.clear", {})
        snapshot = rom.parent / "agent state.e98state"
        calc.save_state(snapshot)
        calc.call("debug.breakpoint.clear", {})
        calc.run(10)
        calc.load_state(snapshot)
        require(calc.status()["cycles"] == 2, "Restore")
        require(
            calc.call("memory.read", {"address": 0xA0000000, "count": 4}) == {"hex": "e0027003"},
            "Memory",
        )
        rows = calc.call("debug.disassemble", {"address": 0xA0000000, "count": 4})
        require("mov #2,r0" in json.dumps(rows), "Disassembly")
        require(
            len(calc.capture("raw")) == 1024 and calc.capture().startswith(b"\x89PNG\r\n\x1a\n"),
            "LCD capture",
        )
        invalid: list[tuple[str, dict[str, object]]] = [
            ("machine.run", {"cycles": 50_000_001}),
            ("debug.callstack.capture", {"enabled": 1}),
            ("debug.freeze.set", {"target": "PC", "value": 0}),
            ("debug.freeze.set", {"target": "M8@0xa0000000", "value": 0}),
            ("debug.freeze.remove", {"index": 0}),
            ("debug.port.write", {"address": 0xA405013A, "width": 2, "value": 0}),
            ("debug.port.write", {"address": 0xA405013A, "width": 1, "value": 256}),
            ("debug.basic.edit", {"name": "A", "value": "-2.5"}),
            ("debug.basic.array.read", {"id": "MAT_A"}),
            (
                "debug.basic.array.edit",
                {"id": "1LIST1", "row": 1, "column": 1, "real": "2.5"},
            ),
            (
                "debug.basic.array.edit",
                {"id": "MAT_A", "row": 0, "column": 1, "real": "2.5"},
            ),
            ("debug.basic.array.read", {"id": "MAT_A\nwait 5"}),
            ("debug.basic.complex.edit", {"name": "A", "real": "1", "imaginary": "2"}),
            ("debug.basic.complex.edit", {"name": "A", "real": "1", "imaginary": "2\nwait 5"}),
            ("debug.basic.enable", {}),
            ("debug.basic.next", {}),
            ("debug.basic.step_over", {}),
            ("debug.basic.step_out", {}),
            ("debug.basic.breakpoint.add", {"program": "D", "offset": 0}),
            ("debug.basic.breakpoint.add", {"program": "D\nwait", "offset": 0}),
            ("keyboard.tap", {"key": "EXE\nwait 1"}),
            ("snapshot.save", {"path": str(snapshot)}),
            ("memory.read", {"address": 0xA44B0000, "count": 2}),
            ("storage.list", {}),
            ("storage.export", {"guest_path": "TEST.G1A", "path": str(rom.parent / "export.bin")}),
        ]
        for method, params in invalid:
            try:
                calc.call(method, params)
            except AgentError:
                pass
            else:
                raise RuntimeError(f"Expected refusal: {method}")
        require(calc.status()["cycles"] == 2, "Refusals leave session responsive")
        require(not (rom.parent / "export.bin").exists(), "Refused storage export has no output")
        require(calc.call("machine.restart", {}) == initial, "Restart")
    requests = [
        {"id": "cap", "method": "protocol.describe"},
        {"id": 1, "method": "machine.run", "params": {"cycles": 2}},
        {"id": 2, "method": "display.capture", "params": {"format": "pbm"}},
        {"id": 3, "method": "not.a.method"},
        {"id": 4, "method": "machine.run", "params": {"cycles": True}},
        {"id": 5, "method": "machine.status"},
    ]
    result = subprocess.run(
        [sys.executable, "-m", "emu98_agent", "--exe", str(exe), "--rom", str(rom)],
        input="\n".join(json.dumps(request) for request in requests) + "\n{malformed\n",
        capture_output=True,
        text=True,
        timeout=30,
        check=True,
    )
    replies = [object_record(json.loads(line)) for line in result.stdout.splitlines()]
    require([reply["id"] for reply in replies] == ["cap", 1, 2, 3, 4, 5, None], "Exact reply IDs")
    require(object_record(replies[0]["result"])["version"] == 1, "Protocol version")
    require(object_record(replies[1]["result"])["cycles"] == 2, "Run RPC")
    require(
        base64.b64decode(str(object_record(replies[2]["result"])["data"])).startswith(
            b"P4\n128 64\n"
        ),
        "PBM RPC",
    )
    require(
        "error" in replies[3] and "error" in replies[4] and "error" in replies[6],
        "Structured errors",
    )
    require(object_record(replies[5]["result"])["cycles"] == 2, "Continued RPC session")


def verify_sd(exe: Path, rom: Path) -> None:
    image = rom.parent / "sd card.bin"
    wrong = rom.parent / "wrong card.bin"
    size = 32 * 1024 * 1024
    with image.open("wb") as media:
        media.truncate(size)
    with wrong.open("wb") as media:
        media.write(b"X")
        media.truncate(size)
    snapshot = rom.parent / "sd.e98state"
    with Calculator(rom, executable=exe, timed_nor=True, sd_image=image) as calc:
        calc.run(2)
        saved = calc.status()
        calc.save_state(snapshot)
    with Calculator(rom, executable=exe, timed_nor=True, sd_image=image) as calc:
        calc.load_state(snapshot)
        require(calc.status() == saved, "SDK restores SD snapshot across processes")
    with Calculator(rom, executable=exe, timed_nor=True, sd_image=wrong) as calc:
        before = calc.status()
        try:
            calc.load_state(snapshot)
        except AgentError:
            pass
        else:
            raise RuntimeError("Wrong SD image accepted")
        require(calc.status() == before, "Wrong card leaves session intact")
    require(image.stat().st_size == size and wrong.stat().st_size == size, "Media size preserved")
    direct = rom.parent / "direct SD.e98state"
    exported = rom.parent / "direct export.img"
    with Calculator(rom, executable=exe, sd_file=image, sd_file_writable=True) as calc:
        calc.save_state(direct)
        require(object_record(calc.status()["sd"])["file_backed"] is True, "Direct SD active")
        calc.call("sd.flush", {})
        calc.call("sd.export", {"path": str(exported)})
        calc.call("sd.eject", {})
        require(object_record(calc.status()["sd"])["present"] is False, "Agent ejected SD")
        with image.open("r+b") as media:
            media.write(b"external edit")
        calc.call("sd.insert", {"path": str(image), "writable": True})
        try:
            calc.load_state(direct)
        except AgentError:
            pass
        else:
            raise RuntimeError("Stale external SD snapshot accepted")
        calc.call("sd.eject", {})
    require(exported.stat().st_size == size, "Agent direct export")


def verify_offline_sd(exe: Path, directory: Path) -> None:
    raw = directory / "portable card.img"
    vhd = directory / "windows card.vhd"
    restored = directory / "converted card.img"
    subprocess.run([exe, "--create-sd-image", "16", raw], check=True, timeout=30)
    subprocess.run([exe, "--convert-sd-image", raw, vhd], check=True, timeout=30)
    result = subprocess.run(
        [exe, "--sd-image-info", vhd], check=True, capture_output=True, text=True, timeout=30
    )
    require(
        object_record(json.loads(result.stdout))
        == {"format": "fixed-vhd", "capacity_bytes": 16 * 1024 * 1024},
        "Offline VHD info",
    )
    subprocess.run([exe, "--convert-sd-image", vhd, restored], check=True, timeout=30)
    require(raw.read_bytes() == restored.read_bytes(), "Offline RAW/VHD/RAW byte equality")
    refused = subprocess.run(
        [exe, "--convert-sd-image", raw, restored], capture_output=True, timeout=30, check=False
    )
    require(refused.returncode != 0, "Offline conversion refuses overwrite")


def verify_cg(exe: Path, directory: Path) -> None:
    rom = directory / "cg.bin"
    image = bytearray(b"\xff" * (32 * 1024 * 1024))
    image[:4] = bytes.fromhex("affe0009")
    image[0x20000:0x20008] = b"CASIOWIN"
    rom.write_bytes(image)
    with Calculator(rom, executable=exe, model="cg50", strict_mmio=True) as calc:
        require(calc.info()["lcd_format"] == "rgb888", "Color display metadata")
        methods = object_record(calc.call("protocol.describe", {}))["methods"]
        require(
            isinstance(methods, list)
            and "storage.import_main" not in methods
            and "sd.insert" not in methods
            and "usb.volume.export" in methods
            and "debug.basic.arrays" not in methods
            and "debug.basic.programs" in methods,
            "CG50 advertises its own device operations",
        )
        calc.call("debug.freeze.set", {"target": "M16@0x8c001000", "value": 1234})
        require(
            calc.call("debug.freeze.list", {})
            == {"freezes": [{"target": "M16@0x8c001000", "value": 1234}]},
            "CG50 RAM freeze",
        )
        calc.call("debug.freeze.clear", {})
        ports = object_record(calc.call("debug.port.list", {}))["ports"]
        require(isinstance(ports, list) and len(ports) > 0, "CG50 editable port catalog")
        require(calc.capture("raw") == bytes(396 * 224 * 3), "Raw RGB frame")
        require(calc.capture("ppm").startswith(b"P6\n396 224\n255\n"), "PPM frame")
        png = calc.capture()
        require(struct.unpack_from(">IIBB", png, 16) == (396, 224, 8, 2), "RGB PNG")
        reply = object_record(calc.call("display.capture", {"format": "raw"}))
        require(reply["width"] == 396 and reply["height"] == 224, "Color API dimensions")
        require(reply["pixel_format"] == "rgb888", "Color API pixel format")
        try:
            calc.capture("pbm")
        except AgentError:
            pass
        else:
            raise RuntimeError("Unqualified CG capture format accepted")
        try:
            calc.call("storage.list", {})
        except AgentError:
            pass
        else:
            raise RuntimeError("Unqualified CG storage accepted")
        before = calc.status()
        require(calc.call("debug.basic.programs", {}) == {"programs": []}, "CG source inspection")
        debug = object_record(calc.call("debug.basic.state", {}))
        require(debug["enabled"] is False and debug["frames"] == [], "CG BASIC starts unbound")
        require(
            calc.call("debug.basic.scalars", {}) == {"variables": []}, "CG missing scalar table"
        )
        volume = directory / "unavailable.img"
        edits: list[tuple[str, dict[str, object]]] = [
            ("debug.basic.enable", {}),
            ("debug.basic.edit", {"name": "A", "value": "5"}),
            ("usb.volume.export", {"path": str(volume)}),
            ("storage.delete", {"guest_paths": ["missing.g3a"]}),
            ("storage.rename", {"guest_path": "missing.g3a", "new_path": "new.g3a"}),
        ]
        for method, params in edits:
            try:
                calc.call(method, params)
            except AgentError as error:
                require(not error.faulted, "Failed CG edit leaves session usable")
            else:
                raise RuntimeError("Synthetic CG storage edit accepted")
            require(calc.status() == before, "CG edit refusal is atomic")
        require(not volume.exists(), "Failed USB export must not publish a partial volume")
        calc.run(16)
        state = directory / "cg.e98state"
        calc.save_state(state)
        calc.run(16)
        calc.load_state(state)
        require(calc.status()["cycles"] == 16 and calc.capture() == png, "CG SDK state roundtrip")
    with Calculator(rom, executable=exe, model="fx1au", strict_mmio=True) as calc:
        methods = object_record(calc.call("protocol.describe", {}))["methods"]
        require(
            isinstance(methods, list)
            and "debug.basic.programs" not in methods
            and "debug.basic.edit" in methods
            and "storage.rename" in methods
            and "storage.import_main" not in methods,
            "fx-1AU has no BASIC interpreter",
        )
    require(rom.read_bytes() == image, "CG input unchanged")


def verify_giii(exe: Path, directory: Path) -> None:
    # Synthetic descriptor and instruction loop, not stock firmware.
    rom = directory / "giii fixture.bin"
    image = bytearray(b"\xff" * 0x3B0000)
    # Leave the guest running at the ten-cycle checkpoint, then let it
    # idle like the OS. The USB refusal paths should not spend their whole
    # settle budgets executing an endless branch under instrumentation.
    # MOV #2,R0 / ADD #3,R0 / MOV #32,R1 / DT R1 / BF -3 / SLEEP / BRA -3 / NOP
    image[:16] = bytes.fromhex("e0027003e12041108bfd001baffd0009")
    image[0x300:0x304] = b"838A"
    image[0x304:0x308] = b"\x00\x55\xff\xff"
    image[0x337] = 2
    image[0x338:0x340] = b"CASIOABS"
    image[0xFFB0:0xFFBE] = b"2019.0318.1507"
    image[0x10000:0x10008] = b"CASIOWIN"
    image[0x10020:0x1002A] = b"03.50.0000"
    image[0xFFFC:0x10000] = (sum(image[:0x300]) + sum(image[0x340:0xFFC0])).to_bytes(4, "big")
    image[0x3AFFF8:0x3AFFFC] = sum(image[0x10000:0x3AFFF8]).to_bytes(4, "big")
    rom.write_bytes(image)
    snapshot = directory / "giii agent.e98state"
    with Calculator(rom, executable=exe) as calc:
        info = calc.info()
        require(
            info["research_only"] is True
            and info["board_code"] == "838A"
            and info["model_ips"] == 59_000_000
            and info["port_q_inputs"] == 6,
            "GIII auto-selected matching board",
        )
        desc = object_record(calc.call("protocol.describe", {}))
        methods = desc["methods"]
        require(
            desc["research_giii"] is True
            and isinstance(methods, list)
            and "snapshot.save" in methods
            and "storage.list" in methods
            and "debug.basic.programs" in methods
            and "sd.insert" not in methods,
            "GIII capability discovery",
        )
        calc.call("debug.breakpoint.add", {"address": 0xA0000000})
        require(calc.boot()["cycles"] == 0, "GIII boot honors the reset-vector breakpoint")
        calc.call("debug.breakpoint.clear", {})
        calc.run(10)
        before = calc.status()
        require(before["cycles"] == 10 and not before["sleeping"], "GIII running before USB probe")
        calc.save_state(snapshot)
        require(len(calc.capture("raw")) == 1024, "GIII SDK LCD frame")
        # Storage is exposed, but an unbooted synthetic guest cannot perform
        # native USB. Its refusal must not change the original state.
        require(
            calc.call("debug.basic.programs", {}) == {"programs": []},
            "Blank guest has no BASIC programs",
        )
        for method in ("storage.list", "sd.eject", "debug.basic.enable"):
            try:
                calc.call(method, {})
            except AgentError as exc:
                require(not exc.faulted, "Unsupported operation must not fault the guest")
            else:
                raise RuntimeError("GIII accepted an unqualified operation")
        require(calc.status() == before, "GIII unsupported operations leave guest intact")
    with Calculator(rom, executable=exe, research_giii=True) as calc:
        calc.load_state(snapshot)
        require(calc.status() == before, "GIII snapshot restored across SDK processes")
        idle = calc.run(512)
        require(
            idle["sleeping"] is True and not idle["illegal"] and not idle["exceptions"],
            "GIII test program reaches SLEEP without a fault",
        )
    calibrated = directory / "calibrated.bin"
    calibrated_image = image.copy()
    calibrated_image[0x300:0x304] = b"837A"
    calibrated.write_bytes(calibrated_image)
    with Calculator(calibrated, executable=exe, virtual_unit=True, port_q="010") as calc:
        info = calc.info()
        require(info["board_code"] == "837A" and info["port_q_inputs"] == 2, "Q calibration")
        calc.call("debug.port.write", {"address": 0xA405011A, "width": 2, "value": 0xFF})
        ports = object_record(calc.call("debug.port.list", {}))["ports"]
        require(
            isinstance(ports, list)
            and {"name": "PQDR", "address": 0xA405013A, "width": 1, "value": 0, "pins": 2} in ports,
            "Q inputs and output latch",
        )
        calc.save_state(directory / "virtual.state")
    with Calculator(calibrated, executable=exe, virtual_unit=True) as calc:
        calc.load_state(directory / "virtual.state")
        require(calc.info()["port_q_inputs"] == 2, "Restored virtual unit calibration")
    require(calibrated.read_bytes() == calibrated_image, "Original prefix untouched")
    native = subprocess.run(
        [exe, "--research-giii", rom, "--agent-session"],
        input="capabilities\nstorage-list\nbasic-debug-enable\nsd-eject\nstatus\nquit\n",
        text=True,
        capture_output=True,
        timeout=30,
        check=True,
    )
    replies = [object_record(json.loads(line)) for line in native.stdout.splitlines()]
    require(
        len(replies) == 6
        and replies[0]["ok"] is True
        and object_record(replies[0]["result"])["research_giii"] is True
        and all(reply["ok"] is False and reply["faulted"] is False for reply in replies[1:4])
        and replies[4]["ok"] is True
        and replies[5]["ok"] is True,
        "Native GIII agent guards cannot be bypassed through raw transport",
    )
    requests = [
        {"id": "cap", "method": "protocol.describe"},
        {"id": "info", "method": "machine.info"},
        {"id": "run", "method": "machine.run", "params": {"cycles": 10}},
        {"id": "storage", "method": "storage.list"},
        {"id": "status", "method": "machine.status"},
    ]
    service = subprocess.run(
        [
            sys.executable,
            "-m",
            "emu98_agent",
            "--exe",
            str(exe),
            "--rom",
            str(rom),
            "--research-giii",
        ],
        input="\n".join(json.dumps(request) for request in requests) + "\n",
        text=True,
        capture_output=True,
        timeout=30,
        check=True,
    )
    responses = [object_record(json.loads(line)) for line in service.stdout.splitlines()]
    require(
        [r["id"] for r in responses] == ["cap", "info", "run", "storage", "status"],
        "GIII service reply IDs",
    )
    require(
        object_record(responses[0]["result"])["research_giii"] is True, "GIII service capabilities"
    )
    require(object_record(responses[1]["result"])["board_code"] == "838A", "GIII service board")
    require(
        object_record(responses[3]["error"])["code"] == "request_error",
        "GIII service capability guard",
    )
    require(
        responses[2]["result"] == responses[4]["result"],
        "GIII refused request leaves service state unchanged",
    )
    require(rom.read_bytes() == image, "GIII original input preserved")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--suite", choices=("all", "core", "sd", "cg", "giii"), default="all")
    args = parser.parse_args()
    exe = Path(args.executable).resolve()
    with tempfile.TemporaryDirectory(prefix="emu98-agent-test-") as directory:
        rom = Path(directory) / "fixture.bin"
        image = bytearray(b"\xff" * (4 * 1024 * 1024))
        image[:8] = bytes.fromhex("e0027003affe0009")
        image[0x10000:0x10008] = b"CASIOWIN"
        rom.write_bytes(image)
        if args.suite in ("all", "core"):
            verify(exe, rom)
        if args.suite in ("all", "cg"):
            verify_cg(exe, rom.parent)
        if args.suite in ("all", "sd"):
            verify_sd(exe, rom)
            verify_offline_sd(exe, rom.parent)
        if args.suite in ("all", "giii"):
            verify_giii(exe, rom.parent)
        require(rom.read_bytes() == image, "Original input preserved")
    print("Agent SDK and JSON Lines requests passed")


if __name__ == "__main__":
    main()
