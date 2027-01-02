#!/usr/bin/env python3
"""Exercise the public line protocol as a persistent automation client."""

import hashlib
import json
import queue
import re
import subprocess
import sys
import tempfile
import threading
from pathlib import Path
from typing import IO, cast


def require(condition: bool, message: str) -> None:
    if not condition:
        raise RuntimeError(message)


def record(line: str) -> dict[str, object]:
    result: object = json.loads(line)
    if not isinstance(result, dict) or not all(isinstance(key, str) for key in result):
        raise RuntimeError("Expected a JSON object")
    return cast(dict[str, object], result)


def pump(stream: IO[str], messages: queue.Queue[str | None]) -> None:
    try:
        for line in stream:
            messages.put(line)
    finally:
        messages.put(None)


def receive(messages: queue.Queue[str | None]) -> dict[str, object]:
    line = messages.get(timeout=10)
    if line is None:
        raise RuntimeError("CLI closed stdout before sending a response")
    return record(line)


def send(stream: IO[str], commands: str) -> None:
    stream.write(commands + "\n")
    stream.flush()


def r0(state: dict[str, object]) -> object:
    registers = state["registers"]
    if not isinstance(registers, list) or len(registers) != 16:
        raise RuntimeError("Expected 16 general-purpose registers")
    return cast(list[object], registers)[0]


def verify_session(executable: Path, rom: Path) -> dict[str, object]:
    directory = rom.parent
    with (directory / "stderr.txt").open("w+", encoding="utf-8") as errors:
        with subprocess.Popen[str](
            [str(executable), str(rom), "--stdio"],
            cwd=directory,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=errors,
            text=True,
            encoding="utf-8",
        ) as process:
            try:
                if process.stdin is None or process.stdout is None:
                    raise RuntimeError("Missing subprocess pipes")
                messages: queue.Queue[str | None] = queue.Queue()
                reader = threading.Thread(
                    target=pump,
                    args=(process.stdout, messages),
                    daemon=True,
                )
                reader.start()
                send(process.stdin, "status")
                initial = receive(messages)
                require(initial["cycles"] == 0 and r0(initial) == 0, "Initial state")
                send(process.stdin, "wait 2\nstatus")
                arithmetic = receive(messages)
                require(arithmetic["cycles"] == 2 and r0(arithmetic) == 5, "Native arithmetic")
                send(process.stdin, "break 0xa0000004\nwait 10\nstatus")
                stopped = receive(messages)
                require(stopped["cycles"] == 2 and stopped["breakpoint"] is True, "Breakpoint")
                send(process.stdin, "clear-break\nwait 10\nstatus")
                resumed = receive(messages)
                require(resumed["cycles"] == 12 and resumed["breakpoint"] is False, "Resume")
                send(process.stdin, "peek 0xa0000000 4")
                require(receive(messages)["value"] == 0xE0027003, "Big-endian memory read")
                send(
                    process.stdin,
                    "press EXE\nrelease EXE\ntap 2\nrelease-all\n"
                    "frame frame.raw\nshot screen.pbm\nframe second.PBM\nshot second.raw\nframe second.png\nflash-save copy.bin\nstatus",
                )
                exported = receive(messages)
                require(exported["illegal"] == 0, "Key and export commands")
                frame = (directory / "frame.raw").read_bytes()
                require(len(frame) == 1024, "LCD dimensions")
                require(
                    (directory / "second.PBM").read_bytes() == b"P4\n128 64\n" + frame, "Frame PBM"
                )
                require((directory / "second.raw").read_bytes() == frame, "Shot RAW")
                require((directory / "second.png").read_bytes().startswith(b"\x89PNG"), "Frame PNG")
                require((directory / "screen.pbm").read_bytes() == b"P4\n128 64\n" + frame, "PBM")
                require((directory / "copy.bin").read_bytes() == rom.read_bytes(), "Flash copy")
                send(process.stdin, "snapshot-save running state.e98state\nstatus")
                snapshot_state = receive(messages)
                require(snapshot_state == exported, "Snapshot is observational")
                send(process.stdin, "wait 100\nsnapshot-load running state.e98state\nstatus")
                require(receive(messages) == snapshot_state, "Live snapshot restore")
                send(process.stdin, "cold-restart\nstatus")
                require(receive(messages) == initial, "Deterministic cold restart")
                send(process.stdin, "wait 2\nstatus")
                require(receive(messages) == arithmetic, "Deterministic replay")
                process.stdin.close()
                require(receive(messages) == arithmetic, "Final state on EOF")
                require(process.wait(timeout=10) == 0, "Normal process exit")
                reader.join(timeout=2)
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait(timeout=10)
    return snapshot_state


def verify_manual_examples(executable: Path, rom: Path) -> None:
    """Execute host API examples. A firmware-free loop cannot evaluate RUN-MAT."""
    docs = Path(__file__).resolve().parents[1] / "docs" / "manual"
    # Each index starts at one. The remaining tutorial examples need a running
    # calculator with RUN-MAT selected and real keyboard/display behavior.
    topics = {
        "calc": (1, 2, 3),
        "memory": (1, 2, 3, 4),
        "memory-check": (1,),
        "screen": (1,),
        "emu": (1, 2, 3),
        "duration": (1,),
        "keyboard": (1,),
        "input": (1, 2, 3),
        "display": (1,),
        "observe": (2,),
        "start": (1,),
    }
    examples: dict[str, list[str]] = {}
    for language in ("en", "zh_CN"):
        for topic, indices in topics.items():
            path = docs / f"lua-{topic}.{language}.md"
            source = path.read_text(encoding="utf-8")
            snippets = re.findall(r"^```lua\n(.*?)\n```", source, re.MULTILINE | re.DOTALL)
            require(len(snippets) >= max(indices), f"Missing Lua examples in {path.name}")
            for index in indices:
                examples.setdefault(snippets[index - 1], []).append(f"{path.name}#{index}")
    # A translated listing identical to its English source only needs one run.
    # Any difference, including changed string literals, gets a separate test.
    code = [f"-- {', '.join(entries)}\ndo\n{snippet}\nend" for snippet, entries in examples.items()]
    code.append('print("EXAMPLES_OK")')
    script = rom.with_name("examples.lua")
    script.write_bytes(("\n".join(code) + "\n").replace("\n", "\r\n").encode("utf-8-sig"))
    result = subprocess.run(
        [str(executable), str(rom), "--lua", str(script), "--isolated"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        timeout=45,
        check=False,
    )
    require(result.returncode == 0, f"Lua examples failed: {result.stderr}")
    require("EXAMPLES_OK" in result.stdout.splitlines(), "Lua examples stopped early")
    count = sum(map(len, examples.values()))
    print(f"Lua manual: {count} English and Chinese listings, {len(examples)} distinct examples")


def verify_sh3(executable: Path, rom: Path) -> None:
    """The same SH3 loop can run on a classic, Slim and second generation board."""
    sh3 = bytearray(rom.read_bytes())
    sh3[0x100:0x10C] = bytes.fromhex("ffffff82ffffffecfffffec0")
    board = rom.with_name("sh3.bin")
    board.write_bytes(sh3)
    for profile, series, slim in [
        ("fx-sh3-boot-experimental", "G", False),
        ("fx-sh3-slim-experimental", "G", True),
        ("fx-sh3-gii-experimental", "GII", False),
    ]:
        script = rom.with_name("board.lua")
        script.write_text(
            f"""assert(calc.model=="{profile}" and calc.rom.series=="{series}")
assert(calc.cpu.architecture=="sh3" and calc.cpu.frequency==14745600)
assert(calc.keyboard.hasKey("LIGHT")=={str(slim).lower()})
assert(calc.keyboard.hasKey("HELP")=={str(slim).lower()})
assert(calc.keyboard.tapCycles("EXE")==6*(calc.cpu.frequency//33))
for _,k in ipairs(calc.keyboard.keys()) do assert(calc.keyboard.hasKey(k)) end
assert(calc.memory.byteOrder=="big" and calc.memory.read16(calc.cpu.pc)==0xe002)
local image=calc.screen.capture()
assert(#image.data==image.stride*image.height)
print("PROFILE_OK")
""",
            encoding="utf-8",
        )
        result = subprocess.run(
            [str(executable), str(board), "--model", profile, "--lua", str(script)],
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
        require(
            result.returncode == 0 and "PROFILE_OK" in result.stdout.splitlines(),
            f"{profile}: {result.stderr}",
        )


def main() -> None:
    executable = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="emu98-cli-") as temporary:
        directory = Path(temporary)
        rom = directory / "synthetic.bin"
        image = bytearray(b"\xff" * (4 * 1024 * 1024))
        # MOV #2,R0; ADD #3,R0; BRA to self; NOP (delay slot).
        image[:8] = bytes.fromhex("e0027003affe0009")
        image[0x10000:0x10008] = b"CASIOWIN"
        rom.write_bytes(image)
        verify_manual_examples(executable, rom)
        verify_sh3(executable, rom)
        inspection = subprocess.run(
            [str(executable), "--identify", str(rom)],
            capture_output=True,
            text=True,
            timeout=10,
            check=True,
        )
        identity = record(inspection.stdout)
        require(identity["sha256"] == hashlib.sha256(image).hexdigest(), "Full image digest")
        require(
            identity["boot_sha256"] == hashlib.sha256(image[:0x10000]).hexdigest()
            and identity["os_sha256"] == hashlib.sha256(image[0x10000:0x250000]).hexdigest(),
            "Independent firmware fingerprints",
        )
        require(
            identity["reference_bootcode"] is False
            and identity["reference_os"] is False
            and identity["os_version"] is None
            and identity["exact_reference"] is False,
            "Candidate firmware is not a validated model",
        )

        def inspect_variant(data: bytearray) -> dict[str, object]:
            variant = directory / "unnamed.bin"
            variant.write_bytes(data)
            return record(
                subprocess.check_output([str(executable), "--identify", str(variant)], text=True)
            )

        board = image.copy()
        board[0x24FEE0:0x24FEE5] = b"497A\xff"
        board[0x24FF18:0x24FF20] = b"CASIOABS"
        require(inspect_variant(board)["sd_enabled"] is True, "SD capability from OS")
        board[0x300:0x305] = b"\xb497A\xff"
        board[0x338:0x340] = b"CASIOABS"
        board[0x24FEE0:0x24FEE5] = b"363B\xff"
        require(inspect_variant(board)["sd_enabled"] is True, "Classic OS SD descriptor")
        board[0x24FEE4] = 0
        require(inspect_variant(board)["sd_enabled"] is False, "SD disabled in guest")
        board[0x300:0x306] = b"\xb497A\xff\xaa"
        board[0x24FEE0:0x24FEE6] = b"802A\x00U"
        mixed = inspect_variant(board)
        require(mixed["sd_slot"] is True and not mixed["sd_enabled"], "SD board with non-SD OS")
        board[0x300:0x306] = b"499A\x00\xaa"
        board[0x24FEE0:0x24FEE6] = b"497A\xff\xaa"
        require(inspect_variant(board)["sd_slot"] is False, "Non-SD board with SD OS")
        board[0x300:0x306] = b"\xb497A\xff\xaa"
        board[0x24FF18:0x24FF20] = bytes(8)
        require(inspect_variant(board)["sd_enabled"] is True, "Boot SD fallback")
        fd = image.copy()
        fd[0x10020:0x10025] = b"01.00"
        fd[0x22FF18:0x22FF20] = b"CASIOABS"
        fd[0x22FFF8:0x22FFFC] = sum(fd[0x10000:0x22FFF8]).to_bytes(4, "big")
        require(inspect_variant(fd)["observed_board_code"] == "fx-FD10 Pro", "FD10 OS layout")
        fd_run = subprocess.run(
            [str(executable), str(directory / "unnamed.bin"), "--stdio"],
            input="device\npress PROG\nrelease-all\npress ANS\nrelease-all\npress DMS\nrelease-all\npress SIDE_EXE\nrelease-all\nwait 1000\n",
            text=True,
            capture_output=True,
            check=True,
        )
        fd_device = record(fd_run.stdout.splitlines()[0])
        fd_keys = fd_device["keys"]
        require(
            fd_device["model"] == "fx-fd10-pro"
            and isinstance(fd_keys, list)
            and "SIDE_EXE" in fd_keys
            and "EXP" not in fd_keys,
            "FD10 keyboard is distinct from GII",
        )
        prefix = fd[:0x260000]
        prefix[0x300:0x305] = b"\xb787A\xff"
        prefix[0x338:0x340] = b"CASIOABS"
        prefix[0xFFB0:0xFFBE] = b"2014.0224.2107"
        prefix[0xFFFC:0x10000] = (sum(prefix[:0x300]) + sum(prefix[0x340:0xFFC0])).to_bytes(
            4, "big"
        )
        prefix[0x25FFFC:] = sum(prefix[0x230000:0x25FFE0]).to_bytes(4, "big")
        info = inspect_variant(prefix)
        require(
            info["sha256"] == hashlib.sha256(prefix).hexdigest() and info["sd_enabled"] is True,
            "FD10 original archive digest and SD",
        )
        variant = directory / "unnamed.bin"
        for offset in (0x100, 0x20000, 0x230000, 0x250000):
            broken = prefix.copy()
            if offset == 0x250000:
                del broken[offset:]
            else:
                broken[offset] ^= 1
            variant.write_bytes(broken)
            result = subprocess.run(
                [str(executable), "--identify", str(variant)], capture_output=True, timeout=10
            )
            require(result.returncode != 0, "Damaged or incomplete FD10 firmware accepted")
        board[0x24FF18:0x24FF20] = b"CASIOABS"
        board[0x24FEE0:0x24FEE5] = b"365E\xff"
        require(
            inspect_variant(board)["sd_enabled"] is False, "Australian OS padding is not a slot"
        )
        denied = subprocess.run(
            [str(executable), str(rom), "--stdio"],
            input="exit-exam\n",
            text=True,
            capture_output=True,
            timeout=10,
        )
        require(
            denied.returncode != 0 and "examination" in denied.stderr.lower(),
            "Exit requires active exam",
        )
        fd[0x11000] ^= 1
        require(inspect_variant(fd)["observed_board_code"] == "", "Invalid FD10 checksum")
        snapshot_state = verify_session(executable, rom)
        fresh = subprocess.run(
            [str(executable), str(rom), "--stdio"],
            cwd=directory,
            input="snapshot-load running state.e98state\nstatus\n",
            capture_output=True,
            text=True,
            encoding="utf-8",
            timeout=10,
            check=False,
        )
        require(fresh.returncode == 0, f"Fresh process restore: {fresh.stderr}")
        require(
            [record(line) for line in fresh.stdout.splitlines()]
            == [snapshot_state, snapshot_state],
            "Cross-process state equality",
        )
        before = (directory / "copy.bin").read_bytes()
        failure = subprocess.run(
            [str(executable), str(rom), "--stdio"],
            cwd=directory,
            input="flash-save copy.bin\n",
            capture_output=True,
            text=True,
            encoding="utf-8",
            timeout=10,
            check=False,
        )
        require(failure.returncode == 1, "Expected command failure")
        error = record(failure.stderr.strip())
        require("refusing to overwrite" in str(error["fault"]), "Structured fault")
        require((directory / "copy.bin").read_bytes() == before, "Output preserved")
        pair_args = [str(executable), "--serial-pair", str(rom), str(rom), "--stdio"]
        pair = subprocess.run(
            pair_args,
            input="wait 2\nleft serial-status\nright serial-status\n",
            cwd=directory,
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
        require(pair.returncode == 0, "Virtual serial pair entry point")
        waits, left_port, right_port, final = [record(line) for line in pair.stdout.splitlines()]
        require(all(value == 0 for value in waits.values()), "Idle cable counters")
        require(left_port == right_port and left_port["control"] == 0, "Independent reset ports")
        require(final["left"] == final["right"], "Equal pair cycle budget")
        refused_pair = subprocess.run(
            pair_args,
            input="left snapshot-save forbidden.e98state\n",
            cwd=directory,
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
        require(refused_pair.returncode != 0, "Unsupported pair snapshot rejected")
        require(not (directory / "forbidden.e98state").exists(), "No partial snapshot")
        require(rom.read_bytes() == image, "Input ROM preserved")
    print("Persistent CLI session, deterministic replay and refusal boundaries passed")


if __name__ == "__main__":
    main()
