#!/usr/bin/env python3
"""Exercise the public line protocol as a persistent automation client."""

import hashlib
import json
import queue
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
            [str(executable), str(rom), "--replay", "-"],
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
                    "down EXE\nup EXE\ntap 2\nrelease-all\n"
                    "frame frame.raw\nshot screen.pbm\nflash-save copy.bin\nstatus",
                )
                exported = receive(messages)
                require(exported["illegal"] == 0, "Key and export commands")
                frame = (directory / "frame.raw").read_bytes()
                require(len(frame) == 1024, "LCD dimensions")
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


def verify_cg_replay(executable: Path, directory: Path) -> None:
    catalog = subprocess.check_output([str(executable), "--profiles"], text=True)
    products = record(catalog)["cg_research_profiles"]
    assert isinstance(products, list)
    require(
        {item["id"]: item["product_name"] for item in products}
        == {
            "cg10": "fx-CG10",
            "cg20": "fx-CG20",
            "cg20cn": "fx-CG20CN",
            "cg20au": "fx-CG20AU",
            "cg50": "fx-CG50",
            "cg50au": "fx-CG50AU",
            "graph90e": "Graph 90+E",
            "cg100": "fx-CG100",
            "graphmathplus": "GRAPH MATH+",
            "fx1au": "fx-1AU GRAPH",
        },
        "CG product catalog",
    )
    rom = directory / "synthetic-cg.bin"
    image = bytearray(b"\xff" * (32 * 1024 * 1024))
    image[:4] = bytes.fromhex("affe0009")
    image[0x20000:0x20008] = b"CASIOWIN"
    rom.write_bytes(image)
    identified = subprocess.check_output(
        [str(executable), "--identify", str(rom), "--model", "cg50"], text=True, timeout=15
    )
    identity = record(identified)
    require(
        identity["profile"] == "cg50"
        and identity["image_bytes"] == len(image)
        and identity["sd_slot"] is False,
        "Explicit CG image identification",
    )
    output = directory / "region.bin"
    invalid = subprocess.run(
        [str(executable), "--cg-init", "fx1au", str(rom), str(output)],
        capture_output=True,
        timeout=15,
    )
    require(invalid.returncode != 0 and not output.exists(), "Reject non-updater fixture inputs")
    args = [
        str(executable),
        str(rom),
        "--model",
        "cg50",
        "--strict-mmio",
        "--cycles",
        "0",
        "--replay",
        "-",
    ]
    result = subprocess.run(
        args,
        cwd=directory,
        input="profile\ndown RIGHT\nrelease-all\nwait 16\nshot cg.ppm\nstatus\n",
        capture_output=True,
        text=True,
        timeout=15,
        check=False,
    )
    require(result.returncode == 0, f"CG replay: {result.stderr}")
    profile, state, final = [record(line) for line in result.stdout.splitlines()]
    require(profile["id"] == "cg50" and profile["lcd_width"] == 396, "CG profile selection")
    require(state["cycles"] == 16 and state == final, "CG replay cycle budget")
    frame = directory / "cg.ppm"
    original = frame.read_bytes()
    header = b"P6\n396 224\n255\n"
    require(original == header + bytes(396 * 224 * 3), "CG RGB frame with LCD off")
    refused = subprocess.run(
        args,
        cwd=directory,
        input="shot cg.ppm\n",
        capture_output=True,
        text=True,
        timeout=15,
        check=False,
    )
    require(refused.returncode != 0 and frame.read_bytes() == original, "CG exclusive output")
    replay = subprocess.run(
        args,
        cwd=directory,
        input="wait 16\nsnapshot-save cg.e98state\nwait 16\nsnapshot-load cg.e98state\nstatus\n",
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    require(replay.returncode == 0, f"CG state replay: {replay.stderr}")
    require(record(replay.stdout.splitlines()[0])["cycles"] == 16, "CG state restore")
    refused = subprocess.run(
        args,
        cwd=directory,
        input="storage-list\n",
        capture_output=True,
        text=True,
        timeout=15,
        check=False,
    )
    require(refused.returncode != 0, "Unqualified CG storage refused")
    require(rom.read_bytes() == image, "CG input flash preserved")


def main() -> None:
    executable = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="emu98-cli-") as temporary:
        directory = Path(temporary)
        verify_cg_replay(executable, directory)
        rom = directory / "synthetic.bin"
        image = bytearray(b"\xff" * (4 * 1024 * 1024))
        # MOV #2,R0; ADD #3,R0; BRA to self; NOP (delay slot).
        image[:8] = bytes.fromhex("e0027003affe0009")
        image[0x10000:0x10008] = b"CASIOWIN"
        rom.write_bytes(image)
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
        subprocess.run(
            [str(executable), str(directory / "unnamed.bin"), "--replay", "-"],
            input="down PROG\nrelease-all\ndown ANS\nrelease-all\ndown DMS\nrelease-all\ndown SIDE_EXE\nrelease-all\nwait 1000\n",
            text=True,
            capture_output=True,
            check=True,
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
            [str(executable), str(rom), "--replay", "-"],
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
            [str(executable), str(rom), "--replay", "-"],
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
            [str(executable), str(rom), "--replay", "-"],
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
        pair_args = [str(executable), "--serial-pair", str(rom), str(rom), "--replay", "-"]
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
