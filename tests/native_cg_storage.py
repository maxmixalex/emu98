"""Private CG storage/MMU acceptance test (no firmware or snapshot in Git).

Supply an owned flash and a matching snapshot at idle Run-Matrix, with an empty
storage root. The test creates its own G3A and never modifies the input files.
"""

import hashlib
import struct
import sys
import tempfile
from pathlib import Path

from emu98_agent import AgentError, Calculator


def probe_g3a() -> bytes:
    """A real two-page SH4 program; it needs neither gint nor a device ID."""
    data = bytearray(0x8104)
    data[:14] = bytes.fromhex("aaacbdaf90889a8dd3fffefffeff")
    data[15] = 0xFE
    struct.pack_into(">I", data, 0x10, (~len(data)) & 0xFFFFFFFF)
    data[14] = (data[0x13] - 0x41) & 255
    data[0x14] = (data[0x13] - 0xB8) & 255
    data[0x24:0x26] = bytes([1, 1])
    struct.pack_into(">I", data, 0x2E, len(data) - 0x7004)
    data[0x40:0x48] = b"E98Probe"
    struct.pack_into(">I", data, 0x5C, len(data))
    data[0x60:0x69] = b"@E98PROBE"
    for off in (0x6B, 0x83, 0x9B, 0xB3, 0xCB, 0xE3, 0xFB, 0x113):
        data[off : off + 9] = b"E98 Probe"
    data[0x130:0x13A] = b"01.00.0000"
    data[0x13C:0x146] = b"2026.12.14"
    data[0xEBC:0xEC8] = b"E98PROBE.g3a"
    for off in (0x1000, 0x4000):
        for y in range(64):
            for x in range(92):
                pixel = 0x03FF if (x // 12 + y // 12) % 2 else 0xFFFF
                struct.pack_into(">H", data, off + 2 * (y * 92 + x), pixel)
    # The original loader maps virtual 0x00300000. Jump into the next page,
    # load a marker and destination, store the marker, then loop at 0x00301006.
    struct.pack_into(">3H", data, 0x7000, 0xD103, 0x412B, 0x0009)
    struct.pack_into(">5H", data, 0x8000, 0xD103, 0xD004, 0x2102, 0xAFFE, 0x0009)
    struct.pack_into(">I", data, 0x7010, 0x00301000)
    struct.pack_into(">2I", data, 0x8010, 0x08101000, 0x12345678)
    struct.pack_into(">H", data, 0x16, ~sum(struct.unpack_from(">8H", data, 0x7100)) & 0xFFFF)
    checksum = sum(data[:0x20] + data[0x24:-4]) & 0xFFFFFFFF
    struct.pack_into(">I", data, 0x20, checksum)
    struct.pack_into(">I", data, len(data) - 4, checksum)
    assert len(data) == 0x8104
    return bytes(data)


def test(executable: Path, rom: Path, model: str, state: Path) -> None:
    original = hashlib.sha256(rom.read_bytes()).digest()
    payload = probe_g3a()
    with tempfile.TemporaryDirectory(prefix="emu98-native-cg-") as temporary:
        work = Path(temporary)
        probe = work / "E98PROBE.G3A"
        probe.write_bytes(payload)
        with Calculator(
            rom, model=model, strict_mmio=True, executable=executable, timeout=150
        ) as calc:
            calc.load_state(state)
            catalog = calc.call("storage.list", {})
            assert isinstance(catalog, dict) and catalog["entries"] == [], "Expected empty root"
            calc.call("storage.import", {"paths": [str(probe)]})

            def verify(name: str) -> None:
                listing = calc.call("storage.list", {})
                assert isinstance(listing, dict)
                assert listing["entries"] == [
                    {"directory": "", "name": probe.name, "size": len(payload)}
                ]
                output = work / name
                calc.call("storage.export", {"guest_path": probe.name, "path": str(output)})
                assert output.read_bytes() == payload

            verify("export.g3a")
            installed = work / "installed.e98state"
            calc.save_state(installed)
            before = calc.status()
            pixels = calc.capture()
            try:
                calc.call("storage.import", {"paths": [str(probe)]})
            except AgentError as error:
                assert "exists" in str(error) and not error.faulted
            else:
                raise AssertionError("CG duplicate import accepted")
            assert calc.status() == before and calc.capture() == pixels

            calc.call("machine.restart", {})
            booted = calc.boot()
            assert booted["illegal"] == booted["exceptions"] == 0
            assert not booted["unknown_mmio"]
            verify("cold-export.g3a")

            # Return to the installed Run-Matrix state and use original keys/menu
            # to launch the new icon; never inject a PC, TLB or filesystem record.
            calc.load_state(installed)
            calc.tap("MENU")
            calc.run(50_000_000)
            calc.tap("LEFT")
            calc.run(20_000_000)
            calc.call("debug.breakpoint.add", {"address": 0x00301006})
            calc.tap("EXE")
            for _ in range(20):
                result = calc.run(50_000_000)
                if result["pc"] == "00301006":
                    break
            assert result["pc"] == "00301006", "Original loader did not reach page two"
            regs = result["registers"]
            assert isinstance(regs, list) and regs[:2] == [0x12345678, 0x08101000]
            assert result["exceptions"] == 1 and result["illegal"] == 0
            assert not result["unknown_mmio"]
            calc.load_state(installed)
            data_file = work / "KEEP.BIN"
            data_file.write_bytes(bytes(range(256)) * 16)
            calc.call("storage.import", {"paths": [str(data_file)]})
            before = calc.status()
            pixels = calc.capture()
            try:
                calc.call("storage.delete", {"guest_paths": [probe.name, "MISSING.BIN"]})
            except AgentError as error:
                assert not error.faulted
            else:
                raise AssertionError("Partial CG deletion accepted")
            assert calc.status() == before and calc.capture() == pixels
            calc.call("storage.rename", {"guest_path": probe.name, "new_path": "RENAMED.G3A"})
            renamed = work / "renamed.g3a"
            calc.call("storage.export", {"guest_path": "RENAMED.G3A", "path": str(renamed)})
            assert renamed.read_bytes() == payload
            calc.call("storage.delete", {"guest_paths": ["RENAMED.G3A"]})
            listing = calc.call("storage.list", {})
            assert isinstance(listing, dict) and listing["entries"] == [
                {"directory": "", "name": data_file.name, "size": data_file.stat().st_size}
            ]
            retained = work / "retained.bin"
            calc.call("storage.export", {"guest_path": data_file.name, "path": str(retained)})
            assert retained.read_bytes() == data_file.read_bytes()
    assert hashlib.sha256(rom.read_bytes()).digest() == original
    print(
        f"PASS {model}: native storage, rollback, rename/delete, cold persistence and G3A page two"
    )


if __name__ == "__main__":
    if len(sys.argv) != 5:
        raise SystemExit("usage: native_cg_storage.py CLI ROM MODEL IDLE_STATE")
    test(
        Path(sys.argv[1]).resolve(),
        Path(sys.argv[2]).resolve(),
        sys.argv[3],
        Path(sys.argv[4]).resolve(),
    )
