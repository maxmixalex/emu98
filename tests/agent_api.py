"""Public JSON Lines / SDK smoke tests on a synthetic flash image."""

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
    require(rom.read_bytes() == image, "CG input unchanged")


def main() -> None:
    exe = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="emu98-agent-test-") as directory:
        rom = Path(directory) / "fixture.bin"
        image = bytearray(b"\xff" * (4 * 1024 * 1024))
        image[:8] = bytes.fromhex("e0027003affe0009")
        image[0x10000:0x10008] = b"CASIOWIN"
        rom.write_bytes(image)
        verify(exe, rom)
        verify_cg(exe, rom.parent)
        verify_sd(exe, rom)
        verify_offline_sd(exe, rom.parent)
        require(rom.read_bytes() == image, "Original input preserved")
    print("Agent SDK and JSON Lines requests passed")


if __name__ == "__main__":
    main()
