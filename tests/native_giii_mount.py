"""Native GIII MSC staging acceptance using a host-side FAT12 writer.

Usage: python tests/native_giii_mount.py EMU98_CLI OWNED_STOCK_350_ROM
No physical disk access and no firmware or state files are distributed.
"""

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

PAYLOAD = b"Emu98 host-mounted FAT12 round trip\r\n"
GUEST_NAME = "MOUNT.TXT"


def host_edit(path: Path) -> None:
    """Edit the detached fixed VHD independently of Emu98's FAT editor."""
    disk = bytearray(path.read_bytes())
    assert disk[-512:-504] == b"conectix"
    assert disk[510:512] == b"\x55\xaa"
    start, sectors = struct.unpack_from("<II", disk, 454)
    boot = start * 512
    assert disk[450] == 1
    sector_size, spc, reserved, fats, roots, total = struct.unpack_from("<HBHBHH", disk, boot + 11)
    fat_size = struct.unpack_from("<H", disk, boot + 22)[0]
    assert sector_size == 512 and spc and fats == 2 and total == sectors
    root = (start + reserved + fats * fat_size) * 512
    data = root + ((roots * 32 + 511) // 512) * 512
    clusters = (sectors - reserved - fats * fat_size - (roots * 32 + 511) // 512) // spc
    assert clusters < 4085 and len(PAYLOAD) <= spc * 512

    def get_fat(cluster: int) -> int:
        word = struct.unpack_from("<H", disk, (start + reserved) * 512 + cluster * 3 // 2)[0]
        return int(word >> 4) if cluster & 1 else int(word & 0xFFF)

    cluster = next(c for c in range(2, clusters + 2) if get_fat(c) == 0)
    for fat in range(fats):
        offset = (start + reserved + fat * fat_size) * 512 + cluster * 3 // 2
        old = struct.unpack_from("<H", disk, offset)[0]
        word = (old & 0xF) | 0xFFF0 if cluster & 1 else (old & 0xF000) | 0xFFF
        struct.pack_into("<H", disk, offset, word)
    slot = next(p for p in range(root, root + roots * 32, 32) if disk[p] in (0, 0xE5))
    entry = bytearray(32)
    entry[:11] = b"MOUNT   TXT"
    entry[11] = 0x20
    struct.pack_into("<H", entry, 26, cluster)
    struct.pack_into("<I", entry, 28, len(PAYLOAD))
    disk[slot : slot + 32] = entry
    offset = data + (cluster - 2) * spc * 512
    disk[offset : offset + spc * 512] = PAYLOAD.ljust(spc * 512, b"\x00")
    # Typical host metadata changes should not be forwarded to the guest.
    disk[440:444] = b"E98M"
    path.write_bytes(disk)


def run(cli: Path, rom: Path, folder: Path) -> None:
    before_rom = hashlib.sha256(rom.read_bytes()).digest()
    vhd, state, volume, output = (
        folder / "mount.vhd",
        folder / "after.state",
        folder / "readback.img",
        folder / "MOUNT.TXT",
    )
    log = folder / "mount.log"
    args = [
        str(cli),
        "--research-giii",
        str(rom),
        "--cycles",
        "200000000",
        "--key",
        "EXIT",
        "--cycles",
        "120000000",
        "--msc-mount-manual",
        str(vhd),
        "--save-state",
        str(state),
    ]
    with (
        log.open("wb") as stderr,
        subprocess.Popen(
            args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=stderr, text=True
        ) as proc,
    ):
        try:
            deadline = time.monotonic() + 60
            while b"Type commit" not in log.read_bytes():
                if proc.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError(log.read_text(errors="replace"))
                time.sleep(0.1)
            host_edit(vhd)
            stdout, _ = proc.communicate("commit\n", timeout=90)
            assert proc.returncode == 0, log.read_text(errors="replace")
            assert not vhd.exists()
            status = json.loads(stdout)
            assert status["exceptions"] == status["illegal"] == 0
            assert not status["usb"]["attached"] and not status["nor"]["busy"]
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    # Separate process, original cold boot, native USB readback.
    subprocess.run(
        [
            str(cli),
            str(rom),
            "--load-state",
            str(state),
            "--restart",
            "--cycles",
            "200000000",
            "--key",
            "EXIT",
            "--cycles",
            "120000000",
            "--msc-read",
            str(volume),
            "--msc-export",
            GUEST_NAME,
            str(folder / "direct.bin"),
        ],
        check=True,
        capture_output=True,
        timeout=90,
    )
    subprocess.run(
        [str(cli), "--msc-get", str(volume), GUEST_NAME, str(output)],
        check=True,
        capture_output=True,
        timeout=10,
    )
    assert output.read_bytes() == (folder / "direct.bin").read_bytes() == PAYLOAD
    assert volume.read_bytes()[440:444] != b"E98M"
    assert hashlib.sha256(rom.read_bytes()).digest() == before_rom
    print(f"PASS {rom.name}: independent FAT12 host edit, native commit and cold readback")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="emu98-native-mount-") as tmp:
        run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(tmp))
