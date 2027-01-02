"""Typed, local Emu98 client. The C++ executable owns all guest state."""

import base64
import binascii
import contextlib
import json
import queue
import struct
import subprocess
import tempfile
import threading
import zlib
from pathlib import Path
from typing import IO, Self, cast

from emu98_agent.automation import MAX_NS, Duration, ScreenCapture, ScriptLimits

MAX_CYCLES = 50_000_000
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


def time_arg(value: object) -> int:
    if not isinstance(value, Duration):
        raise AgentError("Expected a Duration")
    return value.nanoseconds


def json_time(value: object) -> Duration:
    fields = object_record(value)
    if set(fields) != {"nanoseconds"}:
        raise AgentError("Expected a duration object containing nanoseconds")
    return Duration(uint(fields["nanoseconds"], MAX_NS))


def json_limits(value: object) -> ScriptLimits:
    fields = object_record(value)
    if set(fields) - {"cycles", "instructions", "memory_bytes", "output_bytes"}:
        raise AgentError("Unknown Lua budget")
    return ScriptLimits(
        **{k: uint(v, 2**64 - 1, 65536 if k == "memory_bytes" else 0) for k, v in fields.items()}
    )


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


def png_frame(frame: ScreenCapture) -> bytes:
    """One-bit grayscale PNG, preserving the actual LCD pixel polarity."""

    def chunk(kind: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + kind
            + data
            + struct.pack(">I", binascii.crc32(kind + data))
        )

    pixels = bytes(value ^ 255 for value in frame.data)
    scanlines = b"".join(
        b"\0" + pixels[y * frame.stride : y * frame.stride + (frame.width + 7) // 8]
        for y in range(frame.height)
    )
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", frame.width, frame.height, 1, 0, 0, 0, 0))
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
            if capabilities.get("transport") != 1:
                raise AgentError("Unsupported native transport version")
            self._research_giii = capabilities.get("research_giii") is True
            if giii_requested and not self._research_giii:
                raise AgentError("Native executable does not support GIII research transport")
            self._main_files = capabilities.get("main_files") is True
            self._watchpoints = capabilities.get("watchpoints") is True
            self._main_programs = capabilities.get("main_programs") is True
            self._giii_storage = self._research_giii and capabilities.get("storage") is True
            self._giii_basic = self._research_giii and capabilities.get("basic_debugger") is True
        except BaseException:
            self.close()
            raise

    def __enter__(self) -> Self:
        return self

    def __exit__(self, *_args: object) -> None:
        self.close()

    def _request(self, command: str) -> object:
        child = self._process
        if child is None or child.stdin is None or child.poll() is not None:
            raise AgentError("Emu98 child is not running")
        if len(command.encode("utf-8")) > 16384 or any(c in command for c in "\r\n\0"):
            raise AgentError("Command exceeds transport limits")
        try:
            child.stdin.write(command + "\n")
            child.stdin.flush()
            # A GIII write also ejects and reads the entire disk on a cold boot.
            timeout = self._timeout
            if timeout is None:
                timeout = (
                    180.0
                    if (
                        (self._giii_storage and command.startswith("storage-"))
                        or command.startswith(
                            ("main-", "lua ", "wait-ns ", "hold-ns ", "tap-sync ")
                        )
                    )
                    else 30.0
                )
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
        if not self._research_giii:
            return self.run(25_000_000)
        # Keep each native request within the normal SDK cycle limit.
        status = self.run(MAX_CYCLES)
        for _ in range(3):
            if status.get("breakpoint") or status.get("watchpoint_hit") is not None:
                break
            status = self.run(MAX_CYCLES)
        return status

    def execute_lua(
        self, source: str, *, isolated: bool, limits: ScriptLimits = ScriptLimits()
    ) -> dict[str, object]:
        """Execute Lua 5.4 in the current session or a disposable fork.

        Return success, line, output and error. Guest changes made before a
        failure are preserved in current mode. A fork never commits changes.
        """
        if (
            not isinstance(source, str)
            or type(isolated) is not bool
            or not isinstance(limits, ScriptLimits)
        ):
            raise AgentError("Expected Lua source and an explicit session choice")
        payload = source.encode("utf-8")
        if len(payload) > 1024 * 1024:
            raise AgentError("Script exceeds 1 MiB")
        path = self._work / "script.lua"
        try:
            path.write_bytes(payload)
            mode = "isolated" if isolated else "current"
            return object_record(self._request(f"lua {mode} {limits.argument()}"))
        finally:
            path.unlink(missing_ok=True)

    def device(self) -> dict[str, object]:
        """Describe the selected board, processor, key map and display layout."""
        return object_record(self._request("device"))

    def rom_version(self) -> str:
        """Original OS version, or an empty string when identification is unavailable."""
        return str(self._request("rom-version"))

    def is_on(self) -> bool:
        return self.device()["is_on"] is True

    def registers(self) -> tuple[str, ...]:
        return tuple(cast(list[str], self.device()["registers"]))

    def register(self, name: str) -> int:
        return uint(self._request(f"register {token(name)}"), 0xFFFFFFFF)

    def read_memory(self, address: int, width: int = 1) -> int:
        """Read a native-endian value. Width is in bytes."""
        return uint(
            self._request(f"read {uint(address, 0xFFFFFFFF)} {uint(width, 4, 1)}"), 0xFFFFFFFF
        )

    def write_memory(self, address: int, value: int, width: int = 1) -> None:
        """Write mapped RAM only, using the debugger's cache-coherent edit."""
        self._request(
            f"write {uint(address, 0xFFFFFFFF)} {uint(width, 4, 1)} {uint(value, 0xFFFFFFFF)}"
        )

    def read_bytes(self, address: int, count: int) -> bytes:
        result = object_record(
            self._request(f"memory-read {uint(address, 0xFFFFFFFF)} {uint(count, 4096, 1)}")
        )
        return bytes.fromhex(str(result["hex"]))

    def write_bytes(self, address: int, data: bytes) -> None:
        if not isinstance(data, bytes) or not 1 <= len(data) <= 4096:
            raise AgentError("Expected 1..4096 bytes")
        self._request(f"memory-write {uint(address, 0xFFFFFFFF)} {data.hex()}")

    def screen_hash(self) -> str:
        return str(self._request("screen-hash"))

    def pixel(self, x: int, y: int) -> int:
        return uint(self._request(f"pixel {uint(x, 0xFFFFFFFF)} {uint(y, 0xFFFFFFFF)}"), 0xFFFFFFFF)

    def wait(self, duration: Duration) -> None:
        """Advance simulated time. Sub-cycle fractions carry to the next wait or hold."""
        self._request(f"wait-ns {time_arg(duration)}")

    def hold(self, keys: str | list[str], duration: Duration) -> None:
        """Press a physical key or chord, advance simulated time and release."""
        names = [keys] if isinstance(keys, str) else keys
        if not isinstance(names, list) or not 1 <= len(names) <= 64:
            raise AgentError("Expected 1..64 keys")
        self._request(f"hold-ns {time_arg(duration)} " + " ".join(token(k) for k in names))

    def keys(self) -> tuple[str, ...]:
        return tuple(cast(list[str], self.device()["keys"]))

    def has_key(self, key: str) -> bool:
        return self._request(f"has-key {token(key)}") is True

    def tap_cycles(self, key: str) -> int:
        return uint(self._request(f"tap-cycles {token(key)}"), 2**64 - 1)

    def press(self, key: str) -> None:
        self._request(f"press {token(key)}")

    def release(self, key: str) -> None:
        self._request(f"release {token(key)}")

    def tap(self, key: str) -> None:
        """Advance by one complete tap, including the model's release gap."""
        self._request(f"tap-sync {token(key)}")

    def queue_tap(self, key: str) -> None:
        """Queue raw input without advancing. Used for externally clocked simulations."""
        self._request(f"tap {token(key)}")

    def capture_screen(self) -> ScreenCapture:
        raw = object_record(self._request("screen-capture"))
        return ScreenCapture(
            uint(raw["width"], 0xFFFFFFFF, 1),
            uint(raw["height"], 0xFFFFFFFF, 1),
            uint(raw["stride"], 0xFFFFFFFF, 1),
            token(raw["format"]),
            bytes.fromhex(str(raw["hex"])),
        )

    @staticmethod
    def _encode(frame: ScreenCapture, fmt: str) -> bytes:
        if fmt == "raw":
            return frame.data
        if frame.format != "mono1-msb" or frame.stride != (frame.width + 7) // 8:
            raise AgentError("Unsupported pixel format for image encoding")
        if fmt == "pbm":
            return f"P4\n{frame.width} {frame.height}\n".encode("ascii") + frame.data
        if fmt == "png":
            return png_frame(frame)
        raise AgentError("Unknown capture format")

    def capture(self, fmt: str = "png") -> bytes:
        return self._encode(self.capture_screen(), fmt)

    def screenshot(self, path: str | Path, *, replace: bool = False) -> None:
        """Save a PNG, PBM or raw LCD frame according to the filename extension."""
        target = Path(path_arg(path))
        suffix = target.suffix.lower().lstrip(".")
        data = self.capture("raw" if suffix == "bin" else suffix or "png")
        if replace:
            with tempfile.TemporaryDirectory(dir=target.parent) as directory:
                stage = Path(directory) / "image"
                stage.write_bytes(data)
                stage.replace(target)
        else:
            with target.open("xb") as output:
                output.write(data)

    def save_state(self, path: str | Path, *, replace: bool = False) -> None:
        self.call("snapshot.save", {"path": str(path), "replace": replace})

    def load_state(self, path: str | Path) -> None:
        self._request("snapshot-load " + path_arg(path))

    def call(self, method: str, params: dict[str, object]) -> object:
        """Public typed request dispatcher, not a raw command passthrough."""

        def fields(required: set[str], optional: set[str] | None = None) -> None:
            if not required <= params.keys() or params.keys() - required - (optional or set()):
                raise AgentError(f"Invalid parameters for {method}")

        # Apply the same capability predicates to discovery and dispatch.
        unavailable: tuple[str, ...] = ()
        if not self._watchpoints:
            unavailable += ("debug.watchpoint.",)
        if not self._main_files:
            unavailable += ("storage.list_main", "storage.export_main")
        if not self._main_programs:
            unavailable += ("storage.import_main",)
        if self._research_giii:
            unavailable += ("sd.",)
            if not self._giii_storage:
                unavailable += ("storage.list", "storage.export", "storage.import")
            if not self._giii_basic:
                unavailable += ("debug.basic.",)

        def available(name: str) -> bool:
            return not any(
                name.startswith(key) if key.endswith(".") else name == key for key in unavailable
            )

        if not available(method):
            raise AgentError(f"Operation unavailable on this calculator: {method}")
        if method == "protocol.describe":
            fields(set())
            return {
                "version": 1,
                "max_cycles": MAX_CYCLES,
                **({"research_giii": True} if self._research_giii else {}),
                "methods": [name for name in METHODS if available(name)],
            }
        if method == "machine.info":
            fields(set())
            return self.info()
        if method == "machine.status":
            fields(set())
            return self.status()
        if method == "machine.device":
            fields(set())
            return self.device()
        if method == "machine.rom_version":
            fields(set())
            return self.rom_version()
        if method == "cpu.register":
            fields({"name"})
            return self.register(token(params["name"]))
        if method == "keyboard.keys":
            fields(set())
            return list(self.keys())
        if method in ("keyboard.has_key", "keyboard.tap_cycles"):
            fields({"key"})
            key = token(params["key"])
            return self.has_key(key) if method == "keyboard.has_key" else self.tap_cycles(key)
        if method == "machine.wait":
            fields({"duration"})
            self.wait(json_time(params["duration"]))
            return None
        if method == "keyboard.hold":
            fields({"keys", "duration"})
            keys = params["keys"]
            self.hold(
                [token(k) for k in keys] if isinstance(keys, list) else token(keys),
                json_time(params["duration"]),
            )
            return None
        if method == "script.execute":
            fields({"source", "isolated"}, {"limits"})
            if not isinstance(params["source"], str) or type(params["isolated"]) is not bool:
                raise AgentError("Expected Lua source and an explicit session choice")
            return self.execute_lua(
                params["source"],
                isolated=params["isolated"],
                limits=json_limits(params.get("limits", {})),
            )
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
        if method in ("keyboard.tap", "keyboard.press", "keyboard.release"):
            fields({"key"})
            operation = {
                "keyboard.tap": self.tap,
                "keyboard.press": self.press,
                "keyboard.release": self.release,
            }[method]
            operation(token(params["key"]))
            return None
        if method == "keyboard.release_all":
            fields(set())
            return self._request("release-all")
        if method == "display.capture":
            fields(set(), {"format"})
            fmt = token(params.get("format", "png"))
            frame = self.capture_screen()
            data = self._encode(frame, fmt)
            return {
                "format": fmt,
                "width": frame.width,
                "height": frame.height,
                "stride": frame.stride,
                "pixel_format": frame.format,
                "encoding": "base64",
                "data": base64.b64encode(data).decode("ascii"),
            }
        if method == "display.pixel":
            fields({"x", "y"})
            return self.pixel(uint(params["x"], 0xFFFFFFFF), uint(params["y"], 0xFFFFFFFF))
        if method == "memory.write":
            fields({"address", "hex"})
            payload = params["hex"]
            if (
                not isinstance(payload, str)
                or len(payload) > 8192
                or any(c not in "0123456789abcdefABCDEF" for c in payload)
            ):
                raise AgentError("Expected hexadecimal bytes")
            try:
                self.write_bytes(uint(params["address"], 0xFFFFFFFF), bytes.fromhex(payload))
            except ValueError as exc:
                raise AgentError("Expected complete hexadecimal bytes") from exc
            return None
        if method in ("memory.read", "debug.disassemble"):
            fields({"address", "count"})
            command = "memory-read" if method == "memory.read" else "disassemble"
            count = uint(params["count"], 4096 if command == "memory-read" else 256, 1)
            return self._request(f"{command} {uint(params['address'], 0xFFFFFFFF):#x} {count}")
        if method == "debug.watchpoint.add":
            fields({"address", "size", "access"})
            access = params["access"]
            if access not in ("read", "write", "access"):
                raise AgentError("Expected read, write or access")
            start = uint(params["address"], 0xFFFFFFFF)
            size = uint(params["size"], min(0xFFFFFFFF, 2**32 - start), 1)
            return self._request(f"watch-add {start:#x} {size} {access}")
        if method == "debug.watchpoint.remove":
            fields({"index"})
            return self._request(f"watch-remove {uint(params['index'], 63)}")
        if method in ("debug.watchpoint.list", "debug.watchpoint.clear", "debug.watchpoint.resume"):
            fields(set())
            return self._request("watch-" + method.rsplit(".", 1)[1])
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
            fields({"path"}, {"replace"} if method == "snapshot.save" else set())
            replace_state = params.get("replace", False)
            if not isinstance(replace_state, bool):
                raise AgentError("Expected a boolean replace flag")
            command = "snapshot-replace" if replace_state else f"snapshot-{method.split('.')[-1]}"
            return self._request(f"{command} {path_arg(params['path'])}")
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
        if method == "storage.list_main":
            fields(set())
            return self._request("main-list")
        if method == "storage.export_main":
            fields({"directory", "name", "path"})
            directory, name = params["directory"], params["name"]
            if not isinstance(directory, str) or not isinstance(name, str) or not name:
                raise AgentError("Expected a main memory category and filename")
            return self._request(
                f"main-export {quoted(directory)} {quoted(name)} {quoted(path_arg(params['path']))}"
            )
        if method == "storage.list":
            fields(set())
            return self._request("storage-list")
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
            main = method == "storage.import_main"
            fields({"paths"}, {"conflict"} if main else set())
            paths = params["paths"]
            if not isinstance(paths, list) or not paths:
                raise AgentError("Expected a nonempty list of paths")
            command = "main-import" if main else "storage-import"
            conflict = params.get("conflict", "reject")
            if conflict not in ("reject", "replace", "skip"):
                raise AgentError("Expected conflict to be reject, replace or skip")
            if conflict != "reject":
                command += f" --{conflict}"
            return self._request(command + " " + " ".join(quoted(path_arg(p)) for p in paths))
        raise AgentError(f"Unknown method: {method}")


METHODS = [
    "protocol.describe",
    "machine.info",
    "machine.status",
    "machine.run",
    "machine.device",
    "machine.rom_version",
    "cpu.register",
    "keyboard.keys",
    "keyboard.has_key",
    "keyboard.tap_cycles",
    "display.pixel",
    "memory.write",
    "machine.wait",
    "keyboard.hold",
    "script.execute",
    "machine.step",
    "machine.restart",
    "keyboard.tap",
    "keyboard.press",
    "keyboard.release",
    "keyboard.release_all",
    "display.capture",
    "memory.read",
    "debug.disassemble",
    "debug.watchpoint.add",
    "debug.watchpoint.remove",
    "debug.watchpoint.list",
    "debug.watchpoint.clear",
    "debug.watchpoint.resume",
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
    "storage.list_main",
    "storage.export_main",
    "storage.list",
    "storage.export",
]
