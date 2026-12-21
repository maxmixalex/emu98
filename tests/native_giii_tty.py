"""Exercise stock GIII storage in both directions over a POSIX pseudo-terminal."""

import json
import os
import pty
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any

from native_host_serial import FILENAME, PAYLOAD, Peer, decode, packet, storage_command


def receive_file(peer: Peer, info: bytes) -> None:
    # The calculator initiates LINK with a wake byte, then changes line coding.
    assert peer.read(1, time.monotonic() + 8) == b"\x10"
    peer.write(b"\x10")
    for request in (
        packet(5),
        packet(1, 2, b"0" * 12 + b"060401000000115200EVEN1"),
        packet(5, 1),
        packet(1, 9),
    ):
        assert peer.frame() == request
        peer.write(packet(6))
    assert peer.frame() == packet(1, 1)
    peer.write(info)
    metadata = peer.frame()
    assert metadata[:3] == b"\x0145"
    body = decode(metadata)
    assert body[4:12] == f"{len(PAYLOAD):08X}".encode() and body[24:] == FILENAME + b"fls0"
    peer.write(packet(6))
    received = bytearray()
    count = (len(PAYLOAD) + 255) // 256
    for i in range(count):
        frame = peer.frame()
        assert frame[:3] == b"\x0245"
        data = decode(frame)
        assert data[:8] == f"{count:04X}{i + 1:04X}".encode()
        received.extend(data[8:])
        peer.write(packet(6))
    assert received == PAYLOAD and peer.frame() == packet(0x18)
    peer.write(packet(6))


def transfer(cli: Path, folder: Path, rom: Path, info: bytes = b"") -> bytes:
    sending = bool(info)
    master, slave = pty.openpty()
    peer = Peer(master)
    try:
        with subprocess.Popen(
            [cli, "--serial-host", rom, "--replay", "-"],
            cwd=folder,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
            bufsize=1,
        ) as child:
            assert child.stdin and child.stdout
            inp, out = child.stdin, child.stdout

            def send(*lines: str) -> None:
                inp.write("\n".join(lines) + "\n")
                inp.flush()

            def status() -> dict[str, Any]:
                result: dict[str, Any] = json.loads(out.readline())
                return result

            try:
                send(*(["wait 50000000"] * 4), "tap EXIT", *(["wait 40000000"] * 3))
                keys = ("F1", "F2", "F1", "F1", "F6") if info else ("F2",)
                for key in ("E", "F4", "F2", *keys):
                    send(f"tap {key}", "wait 25000000")
                send(f'connect-port "{os.ttyname(slave)}"', "host-status")
                initial = status()
                assert initial["connected"] and initial["baud"] == 9600
                if info:
                    send("tap F1", "wait-ms 16000", "host-status")
                    receive_file(peer, info)
                else:
                    send("wait-ms 1200", "host-status")
                    peer.ack(packet(5))
                    assert status()["dropped"] == 0
                    send("wait-ms 1200", "host-status")
                    peer.ack(packet(1, 2, b"0" * 12 + b"060401000000115200EVEN1"))
                    assert status()["baud"] == 115200
                    send("wait-ms 1200", "host-status")
                    peer.write(packet(1, 1))
                    info = peer.frame()
                    assert info[:3] == b"\x0602" and status()["dropped"] == 0
                    send("wait-ms 16000", "host-status")
                    count = (len(PAYLOAD) + 255) // 256
                    peer.ack(storage_command(0x45, len(PAYLOAD), 1))
                    for i in range(count):
                        chunk = PAYLOAD[i * 256 : (i + 1) * 256]
                        peer.ack(packet(2, 0x45, f"{count:04X}{i + 1:04X}".encode() + chunk))
                    peer.ack(packet(0x18))
                end = status()
                assert end["dropped"] == 0 and end["baud"] == 115200
                assert end["sent"] == peer.received and end["received"] == peer.sent
                send("disconnect-port")
                if not sending:
                    send("flash-save received.bin")
                inp.close()
                final = status()
                assert final["exceptions"] == final["illegal"] == 0 and child.wait(timeout=15) == 0
                return info
            finally:
                if child.poll() is None:
                    child.kill()
    finally:
        os.close(master)
        os.close(slave)


def run(cli: Path, rom: Path) -> None:
    original = rom.read_bytes()
    with tempfile.TemporaryDirectory(prefix="emu98-giii-tty-") as work:
        folder = Path(work).resolve()
        info = transfer(cli, folder, rom)
        saved = folder / "received.bin"
        assert saved.read_bytes()[: len(original)] == original
        transfer(cli, folder, saved, info)
        assert rom.read_bytes() == original
        print(f"PASS GIII host serial cold round trip {len(PAYLOAD)} bytes, zero drops")


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
