"""Owned-ROM LINK file round trip through a real POSIX TTY, not an electrical test."""

import hashlib
import json
import os
import pty
import select
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any

FILENAME = b"E98PTY.G1L"
PAYLOAD = bytes((i * 53 + 17) % 256 for i in range(8193))
PROTECTED = 0x250000
SH4A_REFERENCE = "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac"


def packet(kind: int, sub: int = 0, body: bytes = b"") -> bytes:
    header = bytes((kind,)) + f"{sub:02X}".encode()
    if body:
        escaped = bytearray()
        for value in body:
            if value < 32:
                escaped.extend((92, value + 32))
            elif value == 92:
                escaped.extend((92, 92))
            else:
                escaped.append(value)
        assert len(escaped) <= 1024
        header += f"1{len(escaped):04X}".encode() + escaped
    else:
        header += b"0"
    return header + f"{(-sum(header[1:])) & 255:02X}".encode()


def decode(frame: bytes) -> bytes:
    assert frame[3:4] == b"1"
    result = bytearray()
    pos = 8
    while pos < len(frame) - 2:
        value = frame[pos]
        pos += 1
        if value == 92:
            assert pos < len(frame) - 2, "Truncated escape"
            value = frame[pos]
            pos += 1
            if value != 92:
                assert 32 <= value < 64, "Invalid escape"
                value -= 32
        result.append(value)
    return bytes(result)


def storage_command(sub: int, size: int = 0, overwrite: int = 0) -> bytes:
    body = f"{overwrite:02X}00{size:08X}00{len(FILENAME):02X}00000400".encode()
    return packet(1, sub, body + FILENAME + b"fls0")


class Peer:
    """Independent test host for native Protocol 7 over the POSIX byte stream."""

    def __init__(self, fd: int) -> None:
        self.fd = fd
        self.sent = 0
        self.received = 0

    def write(self, data: bytes) -> None:
        remaining = memoryview(data)
        while remaining:
            count = os.write(self.fd, remaining)
            assert count > 0, "PTY write made no progress"
            self.sent += count
            remaining = remaining[count:]

    def read(self, size: int, deadline: float) -> bytes:
        result = bytearray()
        while len(result) < size:
            remaining = deadline - time.monotonic()
            assert remaining > 0, "PTY response timeout"
            if select.select([self.fd], [], [], remaining)[0]:
                part = os.read(self.fd, size - len(result))
                assert part, "PTY disconnected"
                result.extend(part)
        self.received += len(result)
        return bytes(result)

    def frame(self) -> bytes:
        deadline = time.monotonic() + 8
        header = self.read(4, deadline)
        if header[3:4] == b"1":
            length = self.read(4, deadline)
            size = int(length, 16)
            assert 0 < size <= 1024, "Invalid native frame length"
            frame = header + length + self.read(size + 2, deadline)
        else:
            assert header[3:4] == b"0", "Invalid native frame header"
            frame = header + self.read(2, deadline)
        assert (sum(frame[1:-2]) + int(frame[-2:], 16)) & 255 == 0, "Native checksum"
        return frame

    def ack(self, data: bytes) -> None:
        self.write(data)
        assert self.frame() == packet(6), "Native ACK expected"

    def storage_round_trip(self) -> None:
        count = (len(PAYLOAD) + 255) // 256
        self.ack(storage_command(0x45, len(PAYLOAD), 1))
        for index in range(count):
            data = PAYLOAD[index * 256 : (index + 1) * 256]
            self.ack(packet(2, 0x45, f"{count:04X}{index + 1:04X}".encode() + data))
        self.ack(storage_command(0x44))
        self.write(packet(3))
        metadata = self.frame()
        assert metadata[:3] == b"\x0145", "Native file metadata expected"
        body = decode(metadata)
        assert body[4:12] == f"{len(PAYLOAD):08X}".encode()
        assert body[12:24] == b"000A00000400" and body[24:] == FILENAME + b"fls0"
        self.write(packet(6))
        received = bytearray()
        for index in range(count):
            reply = self.frame()
            assert reply[:3] == b"\x0245", "Native file data expected"
            data = decode(reply)
            assert data[:8] == f"{count:04X}{index + 1:04X}".encode()
            assert len(data[8:]) == min(256, len(PAYLOAD) - index * 256)
            received.extend(data[8:])
            self.write(packet(6))
        assert self.frame() == packet(3), "Native transfer completion expected"
        assert received == PAYLOAD, "Native serial readback mismatch"


def run(executable: Path, folder: Path, args: list[str], script: list[str]) -> None:
    result = subprocess.run(
        [str(executable), *args, "--replay", "-"],
        cwd=folder,
        input="\n".join(script) + "\n",
        capture_output=True,
        text=True,
        check=False,
        timeout=30,
    )
    assert result.returncode == 0, "Native storage verification failed"
    state = json.loads(result.stdout.splitlines()[-1])
    assert state["illegal"] == state["exceptions"] == 0


def serial_round_trip(executable: Path, folder: Path, rom: Path, sh3: bool) -> None:
    master, slave = pty.openpty()
    peer = Peer(master)
    try:
        with subprocess.Popen(
            [str(executable), "--serial-host", str(rom), "--replay", "-", "--nor-compat"],
            cwd=folder,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            bufsize=1,
        ) as child:
            assert child.stdin is not None and child.stdout is not None
            inp, out = child.stdin, child.stdout

            def send(*lines: str) -> None:
                inp.write("\n".join(lines) + "\n")
                inp.flush()

            def record() -> dict[str, Any]:
                line = out.readline()
                assert line, "Physical serial CLI ended unexpectedly"
                value: dict[str, Any] = json.loads(line)
                return value

            def exchange(data: bytes) -> tuple[bytes, dict[str, Any]]:
                send("wait-ms 1200", "host-status")
                peer.write(data)
                return peer.frame(), record()

            try:
                send("wait 25000000" if sh3 else "wait 40000000")
                keys = ("MENU", "E") if sh3 else ("DOWN", "DOWN", "DOWN", "RIGHT", "EXE")
                for key in (*keys, "F4", "F2", "F2"):
                    send(f"tap {key}", "wait 12000000")
                send(f'connect-port "{os.ttyname(slave)}"', "host-status")
                initial = record()
                assert initial["connected"] and initial["baud"] == 9600
                assert initial["parity"] == "none" and initial["stop_bits"] == 2
                response, _ = exchange(packet(5))
                assert response == packet(6)
                data = b"0" * 12 + b"060401000000" + b"115200EVEN1"
                response, negotiated = exchange(packet(1, 2, data))
                assert response == packet(6) and negotiated["baud"] == 115200
                assert negotiated["parity"] == "even" and negotiated["stop_bits"] == 1
                # Never print device identifiers or include them in assertion messages.
                info, counters = exchange(packet(1, 1))
                assert len(info) == 174 and info[:8] == b"\x0602100A4", "Native information frame"
                assert counters["sent"] == 186 and counters["received"] == 57
                # A single bounded real-time execution interval avoids a fixed wait
                # per packet. Each following frame is sent only after its native ACK.
                send("wait-ms 20000", "host-status")
                peer.storage_round_trip()
                peer.ack(packet(0x18))
                ended = record()
                assert ended["dropped"] == 0
                assert ended["sent"] == peer.received and ended["received"] == peer.sent
                assert peer.sent > len(PAYLOAD) and peer.received > len(PAYLOAD)
                send("disconnect-port", "host-status", "serial-status", "flash-save received.bin")
                assert not record()["connected"]
                assert not record()["connected"]
                inp.close()
                final = record()
                assert child.wait(timeout=5) == 0
                assert final["illegal"] == final["exceptions"] == 0
                assert not sh3 or not final["unknown_mmio"]
            finally:
                if child.poll() is None:
                    child.kill()
    finally:
        os.close(master)
        os.close(slave)
    print(f"Native LINK POSIX TTY: {len(PAYLOAD)} bytes each way; zero host drops")


def test(executable: Path, rom: Path, sh3: bool) -> None:
    original = rom.read_bytes()
    if sh3:
        assert len(original) in (0x250000, 0x270000)
        assert sum(original[0x10000:0x24FFF8]) == int.from_bytes(original[0x24FFF8:0x24FFFC], "big")
    else:
        assert hashlib.sha256(original).hexdigest() == SH4A_REFERENCE
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        source = rom
        if sh3:
            (folder / "archive.bin").write_bytes(original.ljust(0x400000, b"\xff"))
            initialize = ["wait 25000000"]
            for key in ("F6", "EXE", "MENU"):
                initialize.extend((f"tap {key}", "wait 15000000"))
            run(
                executable,
                folder,
                ["archive.bin", "--strict-mmio"],
                [*initialize, "flash-save clean.bin"],
            )
            source = folder / "clean.bin"
            assert source.read_bytes()[:PROTECTED] == original[:PROTECTED]
        serial_round_trip(executable, folder, source, sh3)
        assert (folder / "received.bin").read_bytes()[:PROTECTED] == original[:PROTECTED]
        # Reopen saved virtual flash in a fresh process and export through the
        # independent native storage path, rather than trusting the serial echo.
        args = ["received.bin", "--strict-mmio"] if sh3 else ["received.bin"]
        run(
            executable,
            folder,
            args,
            ["wait 25000000" if sh3 else "wait 40000000", "storage-export E98PTY.G1L cold.bin"],
        )
        assert (folder / "cold.bin").read_bytes() == PAYLOAD
    assert rom.read_bytes() == original
    print("Independent cold storage export matched; input ROM and boot/OS unchanged")


if __name__ == "__main__":
    assert len(sys.argv) in (3, 4) and (len(sys.argv) == 3 or sys.argv[3] == "--sh3")
    test(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), len(sys.argv) == 4)
