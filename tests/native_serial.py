"""Owned-ROM regression: the real LINK app, not a host Protocol 7 responder."""

import hashlib
import json
import subprocess
import sys
from pathlib import Path


def test(executable: str, rom: Path) -> None:
    reference = hashlib.sha256(rom.read_bytes()).hexdigest()
    assert reference == "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac"
    data = b"0" * 12 + b"060401000000" + b"115200EVEN1"
    settings = b"\x01021" + f"{len(data):04X}".encode() + data
    settings += f"{(-sum(settings[1:])) & 255:02X}".encode()
    script = ["wait 25000000", "serial-enable"]
    for key in ("DOWN", "DOWN", "DOWN", "RIGHT", "EXE", "F4", "F2", "F2"):
        script.extend((f"tap {key}", "wait 12000000"))
    script.extend(
        (
            "serial-status",
            "serial-rx 053030303730",
            "wait 12000000",
            "serial-tx",
            f"serial-rx {settings.hex()}",
            "wait 18000000",
            "serial-tx",
            "serial-status",
            "serial-rx 013031303646",
            "wait 18000000",
            "serial-tx",
            "serial-rx 183030303730",
            "wait 12000000",
            "serial-tx",
            "serial-status",
        )
    )
    result = subprocess.run(
        [executable, str(rom), "--replay", "-"],
        input="\n".join(script) + "\n",
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    # Device info can contain private hardware identifiers. Never echo the response.
    assert result.returncode == 0, "Native serial guest execution failed"
    records = [json.loads(line) for line in result.stdout.splitlines()]
    assert len(records) == 8, "Unexpected native serial reply count"
    initial, ack, negotiated, config, info, final_ack, closed, state = records
    assert initial["baud"] == 9600 and initial["mode"] == 9 and initial["control"] == 112
    assert ack["hex"] == negotiated["hex"] == final_ack["hex"] == "063030303730"
    assert config["baud"] == 115200 and config["mode"] == 32 and config["control"] == 112
    packet = bytes.fromhex(info["hex"])
    assert len(packet) == 174 and packet[:8] == b"\x0602100A4", "Native device information header"
    assert (sum(packet[1:-2]) + int(packet[-2:], 16)) & 255 == 0, "Native packet checksum"
    assert closed["control"] == closed["incoming"] == closed["outgoing"] == 0
    assert state["illegal"] == state["exceptions"] == 0 and state["sleeping"] is True
    assert hashlib.sha256(rom.read_bytes()).hexdigest() == reference
    print("Native LINK: 9600 8N2, P7 ACK, 115200 8E1, 174-byte device info, clean close")


if __name__ == "__main__":
    test(sys.argv[1], Path(sys.argv[2]))
