"""Typed, local Emu98 client. The C++ executable owns all guest state."""

import base64
import binascii
import contextlib
import hashlib
import json
import queue
import struct
import subprocess
import tempfile
import threading
import zlib
from pathlib import Path
from typing import IO, cast

MAX_CYCLES = 50_000_000
COLOR_LANGUAGE = "e013d00de8a769f1d6125039ac329a4727c272c676e14f5129b0d7003147d7f0"
PROFILE = "gii-sh4a-experimental"


class AgentError(RuntimeError):
    """A rejected request or a failed child transport."""

    def __init__(self, message: str, *, faulted: bool = False) -> None:
        super().__init__(message)
        self.faulted = faulted


def object_record(value: object) -> dict[str, object]:
    if not isinstance(value, dict) or not all(isinstance(key, str) for key in value):
        raise AgentError("Expected a JSON object")
    return cast(dict[str, object], value)


def uint(value: object, maximum: int, minimum: int = 0) -> int:
    if type(value) is not int or not minimum <= value <= maximum:
        raise AgentError(f"Expected an integer in {minimum}..{maximum}")
    return value


def token(value: object) -> str:
    if (
        not isinstance(value, str)
        or not value
        or len(value) > 64
        or any(c.isspace() or ord(c) < 32 for c in value)
    ):
        raise AgentError("Expected a nonempty command token")
    return value


def path_arg(value: object) -> str:
    if not isinstance(value, (str, Path)):
        raise AgentError("Expected a local file path")
    path = str(Path(value).resolve())
    if any(c in path for c in "\r\n\0") or len(path.encode("utf-8")) > 4096:
        raise AgentError("Invalid path")
    return path


def quoted(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def pump(stream: IO[str], messages: queue.Queue[str | None]) -> None:
    try:
        for line in stream:
            messages.put(line)
    finally:
        messages.put(None)


def png_frame(frame: bytes, width: int = 128, height: int = 64) -> bytes:
    """Encode a monochrome LCD or the ClassPad II RGB display."""

    def chunk(kind: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + kind
            + data
            + struct.pack(">I", binascii.crc32(kind + data))
        )

    rgb = (width, height) == (320, 528)
    pixels = frame if rgb else bytes(value ^ 255 for value in frame)
    stride = width * 3 if rgb else width // 8
    scanlines = b"".join(b"\0" + pixels[y * stride : (y + 1) * stride] for y in range(height))
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(
            b"IHDR",
            struct.pack(">IIBBBBB", width, height, 8 if rgb else 1, 2 if rgb else 0, 0, 0, 0),
        )
        + chunk(b"IDAT", zlib.compress(scanlines))
        + chunk(b"IEND", b"")
    )


class Calculator:
    """One persistent child; commands are serialized by the caller."""

    def __init__(
        self,
        rom: str | Path,
        *,
        executable: str | Path = "emu98-cli",
        model: str | None = None,
        virtual_unit: bool = False,
        port_q: str | None = None,
        research_giii: bool = False,
        timed_nor: bool = False,
        sd_image: str | Path | None = None,
        sd_empty: bool = False,
        sd_file: str | Path | None = None,
        sd_file_writable: bool = False,
        timeout: float | None = None,
    ) -> None:
        giii_requested = (
            research_giii or virtual_unit or port_q is not None or model == "giii-sh4a-research"
        )
        if giii_requested and (
            model not in (None, "giii-sh4a-research")
            or timed_nor
            or sd_image is not None
            or sd_empty
            or sd_file is not None
        ):
            raise AgentError("GIII research selects its matching board and NOR; SD is unsupported")
        self._research_giii = research_giii
        self._giii_storage = False
        self._giii_basic = False
        if sum((sd_image is not None, sd_empty, sd_file is not None)) > 1:
            raise AgentError("Choose one SD image or an empty SD slot")
        if sd_file_writable and sd_file is None:
            raise AgentError("Writable direct access requires an SD file")
        if (sd_image is not None or sd_empty) and not timed_nor:
            raise AgentError("SD requires timed NOR mode")
        self._directory = tempfile.TemporaryDirectory(prefix="emu98-agent-")
        self._work = Path(self._directory.name)
        self._errors = (self._work / "stderr.log").open("w+", encoding="utf-8")
        self._messages: queue.Queue[str | None] = queue.Queue()
        self._timeout = timeout
        self._process: subprocess.Popen[str] | None = None
        self._reader: threading.Thread | None = None
        try:
            exe = str(executable)
            if Path(exe).is_file():
                exe = str(Path(exe).resolve())
            command = [exe]
            if research_giii:
                command.append("--research-giii")
            command.append(path_arg(rom))
            if model is not None:
                command.extend(["--model", token(model)])
            if virtual_unit:
                command.append("--virtual-unit")
            if port_q is not None:
                command.extend(["--port-q", token(port_q)])
            command.append("--agent-session")
            if timed_nor:
                command.append("--nor-timed")
            if sd_image is not None:
                command.extend(["--sd", path_arg(sd_image)])
            elif sd_empty:
                command.append("--sd-empty")
            elif sd_file is not None:
                command.extend(
                    ["--sd-file" if sd_file_writable else "--sd-file-ro", path_arg(sd_file)]
                )
            self._process = subprocess.Popen[str](
                command,
                cwd=self._work,
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                stderr=self._errors,
                text=True,
                encoding="utf-8",
                errors="replace",
            )
            if self._process.stdout is None:
                raise AgentError("Missing child stdout")
            self._reader = threading.Thread(
                target=pump, args=(self._process.stdout, self._messages), daemon=True
            )
            self._reader.start()
            capabilities = object_record(self._request("capabilities"))
            self._rgb = capabilities.get("pixel_format") == "rgb888" and (
                capabilities.get("width"),
                capabilities.get("height"),
                capabilities.get("panel_height"),
            ) in ((320, 528, 528), (320, 528, 576))
            panel_height = capabilities.get("panel_height")
            self._touch = self._rgb or panel_height == 270
            self.touch_height = (
                int(panel_height) if self._touch and isinstance(panel_height, int) else 0
            )
            self.width, self.height = (
                (320, 528) if self._rgb else (160, 240) if self._touch else (128, 64)
            )
            if capabilities.get("transport") != 1:
                raise AgentError("Unsupported native transport version")
            self._research_giii = capabilities.get("research_giii") is True
            if giii_requested and not self._research_giii:
                raise AgentError("Native executable does not support GIII research transport")
            self._main_programs = capabilities.get("main_programs") is True
            self._giii_storage = self._research_giii and capabilities.get("storage") is True
            self._giii_basic = self._research_giii and capabilities.get("basic_debugger") is True
        except BaseException:
            self.close()
            raise

    def __enter__(self) -> "Calculator":
        return self

    def __exit__(self, *_args: object) -> None:
        self.close()

    def _request(self, command: str) -> object:
        child = self._process
        if child is None or child.stdin is None or child.poll() is not None:
            raise AgentError("Emu98 child is not running")
        if len(command.encode("utf-8")) > 8192 or any(c in command for c in "\r\n\0"):
            raise AgentError("Command exceeds transport limits")
        try:
            child.stdin.write(command + "\n")
            child.stdin.flush()
            # A GIII write also ejects and reads the entire disk on a cold boot.
            timeout = self._timeout
            if timeout is None:
                timeout = 180.0 if self._giii_storage and command.startswith("storage-") else 30.0
            line = self._messages.get(timeout=timeout)
            if line is None:
                raise AgentError("Emu98 closed its response stream")
            result = object_record(json.loads(line))
        except (OSError, queue.Empty, ValueError, AgentError) as exc:
            child.kill()
            child.wait(timeout=5)
            raise AgentError(f"Emu98 transport failed: {exc}") from exc
        if result.get("ok") is not True:
            raise AgentError(
                str(result.get("error", "Native request failed")),
                faulted=result.get("faulted") is True,
            )
        return result.get("result")

    def close(self) -> None:
        child = self._process
        self._process = None
        if child is not None:
            if child.stdin is not None:
                with contextlib.suppress(OSError):
                    child.stdin.close()
            try:
                child.wait(timeout=2)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait(timeout=5)
            if self._reader is not None:
                self._reader.join(timeout=2)
            if child.stdout is not None:
                child.stdout.close()
        if not self._errors.closed:
            self._errors.close()
        self._directory.cleanup()

    def status(self) -> dict[str, object]:
        return object_record(self._request("status"))

    def info(self) -> dict[str, object]:
        return object_record(self._request("profile")) | object_record(
            self._request("snapshot-base")
        )

    def run(self, cycles: int) -> dict[str, object]:
        self._request(f"wait {uint(cycles, MAX_CYCLES)}")
        return self.status()

    def boot(self) -> dict[str, object]:
        """Advance the startup budget without dismissing any firmware prompts."""
        if self._touch:
            return self._boot_classpad()
        if not self._research_giii:
            return self.run(25_000_000)
        # Keep each native request within the normal SDK cycle limit.
        status = self.run(MAX_CYCLES)
        for _ in range(3):
            if status.get("breakpoint") or status.get("watchpoint_hit") is not None:
                break
            status = self.run(MAX_CYCLES)
        return status

    def _boot_classpad(self) -> dict[str, object]:
        if not self._rgb:
            return self._advance_to(516_500_000)
        # A formatted image can still erase sectors during USB housekeeping.
        # Use the visible selector to distinguish this from first format.
        state = self._advance_to(160_000_000)
        if (
            state.get("breakpoint")
            or hashlib.sha256(self.capture("ppm")).hexdigest() == COLOR_LANGUAGE
        ):
            return state
        return self._advance_to(1_115_000_000)

    def _advance_to(self, target: int) -> dict[str, object]:
        state = self.status()
        while (remaining := target - uint(state["cycles"], 2**64 - 1)) > 0:
            state = self.run(min(remaining, MAX_CYCLES))
            if state.get("breakpoint"):
                break
        return state

    def setup_classpad(self) -> dict[str, object]:
        """First use only. Select English, QWERTY and alkaline batteries."""
        if not self._touch or self.status()["cycles"] != 0:
            raise AgentError("Setup needs a fresh ClassPad region at reset")
        if self._rgb:
            state = self.boot()
            if state.get("breakpoint"):
                raise AgentError("ClassPad II setup interrupted")
            # Only confirm the defaults when the guest is really in the wizard.
            wizard = (
                ("language", COLOR_LANGUAGE),
                ("keyboard", "738f6cbaf92bd545fbaf04edfa1e05f5871b81019d2c6dc788fb44df890eae4b"),
                ("battery", "19fd47e4cdcba6058069e3c241012d58bd8289d7e3e81094bb2085f7313a573e"),
                (
                    "confirmation",
                    "993eb65c6b18bd79c99da62a1a430e8f018fd73f9ed3b546006de43c56f39c35",
                ),
            )
            for page, digest in wizard:
                if hashlib.sha256(self.capture("ppm")).hexdigest() != digest:
                    raise AgentError(f"Expected ClassPad II {page} page")
                self.tap("EXE")
                if self.run(39_000_000).get("breakpoint"):
                    raise AgentError("ClassPad setup interrupted")
            state = self.run(50_000_000)
            menu = "e20746fcfb39ba22a6fbd8cc29779ed30828c0a7c536cc7752b5a6ae41e29d77"
            if state.get("breakpoint") or hashlib.sha256(self.capture("ppm")).hexdigest() != menu:
                raise AgentError("ClassPad II did not reach the menu")
            return state
        for cycle, x, y in (
            (516_500_000, 19, 11),
            (525_500_000, 148, 29),
            (534_500_000, 11, 210),
            (543_500_000, 140, 228),
            (667_100_000, 55, 119),
            (695_700_000, 55, 169),
            (724_300_000, 55, 123),
            (762_900_000, 79, 119),
            (811_500_000, 55, 169),
        ):
            state = self._advance_to(cycle)
            if state.get("breakpoint"):
                return state
            self.touch(x, y)
            if self.status().get("breakpoint"):
                return self.status()
        return self._advance_to(875_100_000)

    def touch(self, x: int, y: int) -> None:
        self.call("touch.tap", {"x": x, "y": y})

    def tap(self, key: str) -> None:
        self._request(f"tap {token(key)}")

    def capture(self, fmt: str = "png") -> bytes:
        if fmt not in {"raw", "ppm" if self._rgb else "pbm", "png"}:
            raise AgentError("Unknown capture format")
        path = self._work / "lcd.raw"
        path.unlink(missing_ok=True)
        self._request("frame lcd.raw")
        try:
            frame = path.read_bytes()
        finally:
            path.unlink(missing_ok=True)
        if self._rgb:
            if len(frame) != self.width * self.height * 3:
                raise AgentError("Invalid RGB frame size")
            if fmt == "ppm":
                return b"P6\n320 528\n255\n" + frame
        elif len(frame) != self.width * self.height // 8:
            raise AgentError("Invalid LCD frame size")
        if fmt == "raw":
            return frame
        if fmt == "pbm":
            return f"P4\n{self.width} {self.height}\n".encode("ascii") + frame
        return png_frame(frame, self.width, self.height)

    def screenshot(self, path: str | Path) -> None:
        data = self.capture()
        with Path(path_arg(path)).open("xb") as output:
            output.write(data)

    def save_state(self, path: str | Path) -> None:
        self._request("snapshot-save " + path_arg(path))

    def load_state(self, path: str | Path) -> None:
        self._request("snapshot-load " + path_arg(path))

    def call(self, method: str, params: dict[str, object]) -> object:
        """Public typed request dispatcher, not a raw command passthrough."""

        def fields(required: set[str], optional: set[str] | None = None) -> None:
            if not required <= params.keys() or params.keys() - required - (optional or set()):
                raise AgentError(f"Invalid parameters for {method}")

        if self._touch and method not in CLASSPAD_METHODS:
            raise AgentError("Method unavailable on ClassPad")
        if self._touch and method in ("touch.down", "touch.move", "touch.tap"):
            fields({"x", "y"})
            x, y = uint(params["x"], self.width - 1), uint(params["y"], self.touch_height - 1)
            return self._request(f"pen-{method.split('.')[1]} {x} {y}")
        if self._touch and method == "touch.up":
            fields(set())
            return self._request("pen-up")
        if self._touch and method == "usb.connect":
            fields({"attached"})
            attached = params["attached"]
            if not isinstance(attached, bool):
                raise AgentError("Expected a boolean cable state")
            return self._request("usb-connect on" if attached else "usb-connect off")
        if self._touch and method in ("usb.enumerate", "usb.eject"):
            fields(set())
            return self._request(method.replace(".", "-"))
        if self._touch and method == "usb.read":
            fields({"sector"})
            return self._request(f"usb-read {uint(params['sector'], 65535)}")
        if self._touch and method == "usb.write":
            fields({"sector", "hex"})
            data = params["hex"]
            if (
                not isinstance(data, str)
                or len(data) != 1024
                or any(c not in "0123456789ABCDEFabcdef" for c in data)
            ):
                raise AgentError("USB writes require one 512-byte sector in hexadecimal")
            return self._request(f"usb-write {uint(params['sector'], 65535)} {data}")
        if self._touch and method == "flash.save":
            fields({"path"})
            return self._request("flash-save " + path_arg(params["path"]))
        if self._touch and method == "machine.setup":
            fields(set())
            return self.setup_classpad()
        if self._touch and method == "protocol.describe":
            fields(set())
            return {
                "version": 1,
                "max_cycles": MAX_CYCLES,
                "methods": CLASSPAD_METHODS,
            }
        unavailable: tuple[str, ...] = ("sd.", "storage.import_main")
        if not self._giii_storage:
            unavailable += ("storage.",)
        if not self._giii_basic:
            unavailable += ("debug.basic.",)
        if self._research_giii and method.startswith(unavailable):
            raise AgentError("This operation is not qualified for the GIII research runtime")
        if method == "protocol.describe":
            fields(set())
            if self._research_giii:
                return {
                    "version": 1,
                    "max_cycles": MAX_CYCLES,
                    "research_giii": True,
                    "methods": [name for name in METHODS if not name.startswith(unavailable)],
                }
            methods = [
                name for name in METHODS if self._main_programs or name != "storage.import_main"
            ]
            return {"version": 1, "max_cycles": MAX_CYCLES, "methods": methods}
        if method == "machine.info":
            fields(set())
            return self.info()
        if method == "machine.status":
            fields(set())
            return self.status()
        if method == "machine.run":
            fields({"cycles"})
            return self.run(uint(params["cycles"], MAX_CYCLES))
        if method == "machine.step":
            fields(set())
            self._request("step-cycle")
            return self.status()
        if method == "machine.restart":
            fields(set(), {"cut"})
            cut = params.get("cut")
            if cut is not None and cut not in ("unchanged", "partial", "complete"):
                raise AgentError("Invalid NOR cut outcome")
            self._request("cold-restart" if cut is None else f"cold-restart {cut}")
            return self.status()
        if method in ("keyboard.tap", "keyboard.down", "keyboard.up"):
            fields({"key"})
            return self._request(f"{method.split('.')[1]} {token(params['key'])}")
        if method == "keyboard.release_all":
            fields(set())
            return self._request("release-all")
        if method == "display.capture":
            fields(set(), {"format"})
            fmt = token(params.get("format", "png"))
            data = self.capture(fmt)
            return {
                "format": fmt,
                "width": self.width,
                "height": self.height,
                "encoding": "base64",
                "data": base64.b64encode(data).decode("ascii"),
            }
        if method in ("memory.read", "debug.disassemble"):
            fields({"address", "count"})
            command = "memory-read" if method == "memory.read" else "disassemble"
            count = uint(params["count"], 4096 if command == "memory-read" else 256, 1)
            return self._request(f"{command} {uint(params['address'], 0xFFFFFFFF):#x} {count}")
        if method in ("debug.breakpoint.add", "debug.breakpoint.remove"):
            fields({"address"})
            return self._request(
                f"break-{method.split('.')[-1]} {uint(params['address'], 0xFFFFFFFF):#x}"
            )
        if method in ("debug.breakpoint.list", "debug.breakpoint.clear"):
            fields(set())
            return self._request("break-list" if method.endswith("list") else "clear-break")
        if method == "debug.breakpoint.condition.add":
            fields({"address", "expression"})
            expression = params["expression"]
            if (
                not isinstance(expression, str)
                or not expression
                or len(expression) > 160
                or any(ord(c) < 32 or ord(c) > 126 for c in expression)
            ):
                raise AgentError("Expected a printable ASCII breakpoint expression")
            return self._request(
                f"break-if-add {uint(params['address'], 0xFFFFFFFF):#x} {expression}"
            )
        if method == "debug.breakpoint.condition.remove":
            fields({"address"})
            return self._request(f"break-if-remove {uint(params['address'], 0xFFFFFFFF):#x}")
        if method in ("debug.breakpoint.condition.list", "debug.breakpoint.condition.clear"):
            fields(set())
            return self._request("break-if-list" if method.endswith("list") else "break-if-clear")
        if method == "debug.freeze.set":
            fields({"target", "value"})
            target = token(params["target"])
            if len(target) > 32:
                raise AgentError("Invalid freeze target")
            return self._request(f"freeze-set {target} {uint(params['value'], 0xFFFFFFFF):#x}")
        if method == "debug.freeze.remove":
            fields({"index"})
            return self._request(f"freeze-remove {uint(params['index'], 127)}")
        if method in ("debug.freeze.list", "debug.freeze.clear", "debug.port.list"):
            fields(set())
            commands = {
                "debug.freeze.list": "freeze-list",
                "debug.freeze.clear": "freeze-clear",
                "debug.port.list": "port-list",
            }
            return self._request(commands[method])
        if method == "debug.port.write":
            fields({"address", "width", "value"})
            addr = uint(params["address"], 0xFFFFFFFF)
            width = uint(params["width"], 4, 1)
            value = uint(params["value"], 0xFFFFFFFF)
            return self._request(f"port-write {addr:#x} {width} {value:#x}")
        if method == "debug.callstack.capture":
            fields({"enabled"})
            if not isinstance(params["enabled"], bool):
                raise AgentError("Expected boolean capture flag")
            return self._request("call-stack-capture " + ("on" if params["enabled"] else "off"))
        if method in ("debug.callstack.clear", "debug.callstack.list", "debug.basic.scalars"):
            fields(set())
            commands = {
                "debug.callstack.clear": "call-stack-clear",
                "debug.callstack.list": "call-stack-list",
                "debug.basic.scalars": "basic-scalars",
            }
            return self._request(commands[method])
        basic_commands = {
            "debug.basic.programs": "basic-programs",
            "debug.basic.arrays": "basic-arrays",
            "debug.basic.strings": "basic-strings",
            "debug.basic.state": "basic-debug-state",
            "debug.basic.enable": "basic-debug-enable",
            "debug.basic.disable": "basic-debug-disable",
            "debug.basic.breakpoint.clear": "basic-break-clear",
            "debug.basic.next": "basic-next",
            "debug.basic.step_over": "basic-step-over",
            "debug.basic.step_out": "basic-step-out",
            "debug.basic.resume": "basic-resume",
        }
        if method in basic_commands:
            fields(set())
            return self._request(basic_commands[method])
        if method == "debug.basic.string.edit":
            fields({"number", "expected_hex", "value"})
            number = uint(params["number"], 20, 1)
            old, replacement = params["expected_hex"], params["value"]
            if (
                not isinstance(old, str)
                or not isinstance(replacement, str)
                or len(old) != 2 * len(replacement)
                or len(replacement) > 2048
                or any(c not in "0123456789ABCDEF" for c in old)
                or any(not 32 <= ord(c) <= 126 for c in replacement)
            ):
                raise AgentError("Expected same-length printable ASCII and exact uppercase hex")
            return self._request(f"basic-string-edit {number} {quoted(old)} {quoted(replacement)}")
        if method in ("debug.basic.breakpoint.add", "debug.basic.breakpoint.remove"):
            fields({"program", "offset"})
            name = params["program"]
            if (
                not isinstance(name, str)
                or not 1 <= len(name) <= 8
                or any(not (32 <= ord(c) <= 126 or c == "\u2212") for c in name)
            ):
                raise AgentError("Expected recognized native BASIC program name")
            offset = uint(params["offset"], 0xFFFFFFFF)
            verb = method.split(".")[-1]
            return self._request(f"basic-break-{verb} {quoted(name)} {offset}")
        if method == "debug.basic.array.read":
            fields({"id"})
            return self._request(f"basic-array-read {token(params['id'])}")
        if method == "debug.basic.array.edit":
            fields({"id", "row", "column", "real"}, {"imaginary"})
            array_id = token(params["id"])
            row = uint(params["row"], 999, 1)
            column = uint(params["column"], 255, 1)
            real = token(params["real"])
            imaginary = " " + token(params["imaginary"]) if "imaginary" in params else ""
            return self._request(f"basic-array-edit {array_id} {row} {column} {real}{imaginary}")
        if method == "debug.basic.complex.edit":
            fields({"name", "real", "imaginary"})
            name = token(params["name"])
            if len(name) != 1 or not "A" <= name <= "Z":
                raise AgentError("Expected scalar A..Z")
            return self._request(
                f"basic-complex-edit {name} {token(params['real'])} {token(params['imaginary'])}"
            )
        if method == "debug.basic.edit":
            fields({"name", "value"})
            name = token(params["name"])
            if len(name) != 1 or not "A" <= name <= "Z":
                raise AgentError("Expected scalar A..Z")
            return self._request(f"basic-scalar-edit {name} {token(params['value'])}")
        if method in ("snapshot.save", "snapshot.load"):
            fields({"path"})
            return self._request(f"snapshot-{method.split('.')[-1]} {path_arg(params['path'])}")
        if method == "sd.insert":
            fields({"path"}, {"writable"})
            writable = params.get("writable", False)
            if not isinstance(writable, bool):
                raise AgentError("Expected boolean writable flag")
            command = "sd-insert" if writable else "sd-insert-ro"
            return self._request(f"{command} {quoted(path_arg(params['path']))}")
        if method in ("sd.eject", "sd.flush"):
            fields(set())
            return self._request("sd-eject" if method == "sd.eject" else "sd-flush")
        if method == "sd.export":
            fields({"path"})
            return self._request(f"sd-save {quoted(path_arg(params['path']))}")
        if method == "storage.list":
            fields(set(), {"directory"} if self._touch else None)
            suffix = " " + token(params["directory"]) if "directory" in params else ""
            return self._request("storage-list" + suffix)
        if method == "storage.export":
            fields({"guest_path", "path"})
            guest = params["guest_path"]
            if self._giii_storage:
                if (
                    not isinstance(guest, str)
                    or not guest
                    or len(guest.encode("utf-8")) > 4096
                    or any(c in guest for c in "\r\n\0")
                ):
                    raise AgentError("Invalid FAT guest path")
                guest = quoted(guest)
            else:
                guest = token(guest)
            return self._request(f"storage-export {guest} {quoted(path_arg(params['path']))}")
        if method in ("storage.import", "storage.import_main"):
            if method == "storage.import_main" and not self._main_programs:
                raise AgentError("Main memory import requires a GII SH4A system")
            fields({"paths"}, {"directory"} if self._touch else None)
            paths = params["paths"]
            if not isinstance(paths, list) or not 1 <= len(paths) <= 16:
                raise AgentError("Expected 1..16 paths")
            command = "main-import" if method == "storage.import_main" else "storage-import"
            if "directory" in params:
                command += " --directory " + token(params["directory"])
            return self._request(command + " " + " ".join(quoted(path_arg(p)) for p in paths))
        raise AgentError(f"Unknown method: {method}")


METHODS = [
    "protocol.describe",
    "machine.info",
    "machine.status",
    "machine.run",
    "machine.step",
    "machine.restart",
    "keyboard.tap",
    "keyboard.down",
    "keyboard.up",
    "keyboard.release_all",
    "display.capture",
    "memory.read",
    "debug.disassemble",
    "debug.breakpoint.add",
    "debug.breakpoint.remove",
    "debug.breakpoint.list",
    "debug.breakpoint.clear",
    "debug.breakpoint.condition.add",
    "debug.breakpoint.condition.remove",
    "debug.breakpoint.condition.list",
    "debug.breakpoint.condition.clear",
    "debug.freeze.set",
    "debug.freeze.remove",
    "debug.freeze.list",
    "debug.freeze.clear",
    "debug.port.list",
    "debug.port.write",
    "debug.callstack.capture",
    "debug.callstack.clear",
    "debug.callstack.list",
    "debug.basic.scalars",
    "debug.basic.arrays",
    "debug.basic.strings",
    "debug.basic.string.edit",
    "debug.basic.array.read",
    "debug.basic.array.edit",
    "debug.basic.edit",
    "debug.basic.complex.edit",
    "debug.basic.programs",
    "debug.basic.state",
    "debug.basic.enable",
    "debug.basic.disable",
    "debug.basic.breakpoint.add",
    "debug.basic.breakpoint.remove",
    "debug.basic.breakpoint.clear",
    "debug.basic.next",
    "debug.basic.step_over",
    "debug.basic.step_out",
    "debug.basic.resume",
    "snapshot.save",
    "snapshot.load",
    "sd.insert",
    "sd.eject",
    "sd.flush",
    "sd.export",
    "storage.import",
    "storage.import_main",
    "storage.list",
    "storage.export",
]

CLASSPAD_METHODS = [
    "protocol.describe",
    "machine.info",
    "machine.status",
    "machine.run",
    "machine.step",
    "machine.restart",
    "machine.setup",
    "touch.down",
    "touch.move",
    "touch.up",
    "touch.tap",
    "keyboard.tap",
    "keyboard.down",
    "keyboard.up",
    "keyboard.release_all",
    "display.capture",
    "memory.read",
    "debug.disassemble",
    "debug.breakpoint.add",
    "debug.breakpoint.remove",
    "debug.breakpoint.list",
    "debug.breakpoint.clear",
    "snapshot.save",
    "snapshot.load",
    "flash.save",
    "usb.connect",
    "usb.enumerate",
    "usb.read",
    "usb.write",
    "usb.eject",
    "storage.list",
    "storage.import",
    "storage.export",
]
