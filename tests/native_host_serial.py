"""Owned-ROM LINK regression through a real POSIX pseudoterminal, not a UART electrical test."""

import hashlib
import json
import os
import pty
import select
import subprocess
import sys
import time
from pathlib import Path
from typing import Any


def test(executable: str, rom: Path) -> None:
    reference = hashlib.sha256(rom.read_bytes()).hexdigest()
    assert reference == "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac"
    master, slave = pty.openpty()
    try:
        with subprocess.Popen(
            [executable, "--serial-host", str(rom), "--replay", "-", "--nor-compat"],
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

            def receive(size: int) -> bytes:
                result = bytearray()
                deadline = time.monotonic() + 8
                while len(result) < size:
                    remaining = deadline - time.monotonic()
                    assert remaining > 0, "PTY response timeout"
                    if select.select([master], [], [], remaining)[0]:
                        result.extend(os.read(master, size - len(result)))
                return bytes(result)

            def exchange(packet: bytes, size: int) -> tuple[bytes, dict[str, Any]]:
                send("wait-ms 1200", "host-status")
                assert os.write(master, packet) == len(packet)
                response = receive(size)
                return response, record()

            try:
                send("wait 25000000")
                for key in ("DOWN", "DOWN", "DOWN", "RIGHT", "EXE", "F4", "F2", "F2"):
                    send(f"tap {key}", "wait 12000000")
                send(f'connect-port "{os.ttyname(slave)}"', "host-status")
                initial = record()
                assert initial["connected"] and initial["baud"] == 9600
                assert initial["parity"] == "none" and initial["stop_bits"] == 2
                ack = b"\x0600070"
                response, _ = exchange(b"\x0500070", 6)
                assert response == ack
                data = b"0" * 12 + b"060401000000" + b"115200EVEN1"
                settings = b"\x01021" + f"{len(data):04X}".encode() + data
                settings += f"{(-sum(settings[1:])) & 255:02X}".encode()
                response, negotiated = exchange(settings, 6)
                assert response == ack and negotiated["baud"] == 115200
                assert negotiated["parity"] == "even" and negotiated["stop_bits"] == 1
                # Do not print device identifiers or include them in assertion messages.
                packet, _ = exchange(b"\x010106F", 174)
                assert packet[:8] == b"\x0602100A4", "Native device information header"
                assert (sum(packet[1:-2]) + int(packet[-2:], 16)) & 255 == 0
                response, ended = exchange(b"\x1800070", 6)
                assert response == ack and ended["dropped"] == 0
                assert ended["sent"] == 192 and ended["received"] == 63
                send("disconnect-port", "host-status", "serial-status")
                assert not record()["connected"]
                assert not record()["connected"]
                inp.close()
                final = record()
                assert child.wait(timeout=5) == 0
                assert final["illegal"] == final["exceptions"] == 0
            finally:
                if child.poll() is None:
                    child.kill()
    finally:
        os.close(master)
        os.close(slave)
    assert hashlib.sha256(rom.read_bytes()).hexdigest() == reference
    print("Native LINK through POSIX PTY: live attach, 9600 8N2 -> 115200 8E1, clean close")


if __name__ == "__main__":
    test(sys.argv[1], Path(sys.argv[2]))
