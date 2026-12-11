"""Opt-in native SH3 SD/FAT16 round trip; host parser is independent of SDHI."""

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


class Fat16:
    """Minimal independent FAT16 fixture writer and readback parser."""

    def __init__(self, image: Path) -> None:
        self.path = image
        self.data = bytearray(image.read_bytes())
        assert self.data[510:512] == b"\x55\xaa"
        boot = self.u32(454) * 512
        assert self.u16(boot + 11) == 512 and self.data[boot + 54 : boot + 62] == b"FAT16   "
        self.cluster_bytes = self.data[boot + 13] * 512
        self.fat_bytes = self.u16(boot + 22) * 512
        self.fat = boot + self.u16(boot + 14) * 512
        self.fat_count = self.data[boot + 16]
        self.root = self.fat + self.fat_count * self.fat_bytes
        self.root_size = self.u16(boot + 17) * 32
        self.data_start = self.root + (self.root_size + 511) // 512 * 512

    def u16(self, offset: int) -> int:
        return int(struct.unpack_from("<H", self.data, offset)[0])

    def u32(self, offset: int) -> int:
        return int(struct.unpack_from("<I", self.data, offset)[0])

    def cluster(self, number: int) -> int:
        assert 2 <= number < self.fat_bytes // 2
        offset = self.data_start + (number - 2) * self.cluster_bytes
        assert offset + self.cluster_bytes <= len(self.data)
        return offset

    def install(self, name: bytes, payload: bytes) -> None:
        count = (len(payload) + self.cluster_bytes - 1) // self.cluster_bytes
        for i in range(count):
            cluster = i + 2
            for fat in range(self.fat_count):
                entry = self.fat + fat * self.fat_bytes + cluster * 2
                assert self.u16(entry) == 0
                struct.pack_into("<H", self.data, entry, cluster + 1 if i + 1 < count else 0xFFFF)
            block = payload[i * self.cluster_bytes : (i + 1) * self.cluster_bytes]
            offset = self.cluster(cluster)
            self.data[offset : offset + len(block)] = block
        assert self.data[self.root] == 0
        self.data[self.root : self.root + 11] = name
        self.data[self.root + 11] = 0x20
        struct.pack_into("<HI", self.data, self.root + 26, 2, len(payload))
        self.path.write_bytes(self.data)

    def read(self, name: bytes) -> bytes:
        for offset in range(self.root, self.root + self.root_size, 32):
            if self.data[offset : offset + 11].upper() != name:
                continue
            cluster, size = self.u16(offset + 26), self.u32(offset + 28)
            seen = set()
            result = bytearray()
            while cluster < 0xFFF8:
                assert cluster not in seen
                seen.add(cluster)
                start = self.cluster(cluster)
                result.extend(self.data[start : start + self.cluster_bytes])
                next_cluster = self.u16(self.fat + cluster * 2)
                for fat in range(1, self.fat_count):
                    assert self.u16(self.fat + fat * self.fat_bytes + cluster * 2) == next_cluster
                cluster = next_cluster
            assert len(result) >= size and len(result) - size < self.cluster_bytes
            return bytes(result[:size])
        raise AssertionError("Native FAT16 directory did not contain the expected file")


def test(executable: Path, rom: Path, metadata_variant: bool = False) -> None:
    prefix = rom.read_bytes()
    assert len(prefix) in (0x250000, 0x270000)
    assert sum(prefix[0x10000:0x24FFF8]) == int.from_bytes(prefix[0x24FFF8:0x24FFFC], "big")
    if metadata_variant:
        # Change an erased byte in the reserved OS footer and repair the
        # original additive checksum. No instruction or resource changes.
        # The resulting local test fixture is deliberately not in the known
        # digest table, exercising structural admission and native Bfile.
        modified = bytearray(prefix)
        assert modified[0x24FFF4] == 0xFF
        modified[0x24FFF4] = 0xFE
        modified[0x24FFF8:0x24FFFC] = sum(modified[0x10000:0x24FFF8]).to_bytes(4, "big")
        prefix = bytes(modified)
    payload = bytes((i * 53 + 17) % 256 for i in range(8193))
    name = b"E98SD   G1L"
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        (folder / "archive.bin").write_bytes(prefix.ljust(0x400000, b"\xff"))
        for card in ("source.img", "return.img"):
            subprocess.run(
                [str(executable), "--create-sd-image", "32", card],
                cwd=folder,
                check=True,
                capture_output=True,
                timeout=30,
            )
        (folder / "E98SD.G1L").write_bytes(payload)
        subprocess.run(
            [str(executable), "--sd-edit", "source.img", "import", "E98SD.G1L", "E98SD.G1L"],
            cwd=folder,
            check=True,
            capture_output=True,
            timeout=30,
        )
        assert Fat16(folder / "source.img").read(name) == payload
        source_digest = hashlib.sha256((folder / "source.img").read_bytes()).digest()

        def run(args: list[str], script: list[str]) -> list[dict[str, Any]]:
            result = subprocess.run(
                [str(executable), *args, "--strict-mmio", "--replay", "-"],
                input="\n".join(script) + "\n",
                cwd=folder,
                capture_output=True,
                text=True,
                timeout=120,
                check=False,
            )
            assert result.returncode == 0, f"Native SH3 SD execution failed: {result.stderr}"
            records = [json.loads(line) for line in result.stdout.splitlines()]
            state = records[-1]
            assert state["illegal"] == state["exceptions"] == 0 and not state["unknown_mmio"]
            return records

        def keys(sequence: tuple[str, ...], wait: int = 3_000_000) -> list[str]:
            return [command for key in sequence for command in (f"tap {key}", f"wait {wait}")]

        # Original MEMORY app: SD -> file selection -> copy -> Storage -> ROOT.
        state = run(
            ["archive.bin", "--sd-file-ro", "source.img"],
            [
                "wait 25000000",
                *keys(("F6", "EXE", "MENU"), 15_000_000),
                *keys(("F",), 12_000_000),
                *keys(("F3",), 10_000_000),
                *keys(("F1", "F2", "2", "EXE")),
                "wait 15000000",
                "flash-save copied.bin",
            ],
        )[-1]
        assert state["sd"]["sectors_read"] > 0 and state["sd"]["sectors_written"] == 0
        assert (folder / "copied.bin").read_bytes()[:0x250000] == prefix[:0x250000]
        assert hashlib.sha256((folder / "source.img").read_bytes()).digest() == source_digest
        catalog = run(["copied.bin"], ["wait 25000000", "storage-list"])[0]
        paths = [
            entry["name"] for entry in catalog["entries"] if entry["name"].upper() == "E98SD.G1L"
        ]
        assert len(paths) == 1
        run(["copied.bin"], ["wait 25000000", f"storage-export {paths[0]} readback.bin"])
        assert (folder / "readback.bin").read_bytes() == payload
        # Original MEMORY app: Storage -> file selection -> copy -> SD -> ROOT.
        state = run(
            ["copied.bin", "--sd-file", "return.img"],
            [
                "wait 25000000",
                *keys(("MENU", "F", "F2", "F1", "F2", "2", "EXE")),
                "wait 20000000",
                "sd-flush",
                "snapshot-save card.state",
                "snapshot-load card.state",
            ],
        )[-1]
        assert state["sd"]["sectors_written"] > 0
        assert Fat16(folder / "return.img").read(name) == payload
        # Host native Bfile import while a file-backed card is attached. Its
        # transaction must not modify the external file or guest SD state.
        (folder / "HOST.TXT").write_bytes(b"independent internal file")
        return_digest = hashlib.sha256((folder / "return.img").read_bytes()).digest()
        state = run(
            ["copied.bin", "--sd-file", "return.img"],
            ["wait 25000000", "storage-import HOST.TXT", "storage-export HOST.TXT host-read.bin"],
        )[-1]
        assert state["sd"]["sectors_written"] == 0
        assert (folder / "host-read.bin").read_bytes() == b"independent internal file"
        assert hashlib.sha256((folder / "return.img").read_bytes()).digest() == return_digest
        print(
            f"{rom.name}: native SH3 FAT16 read/write {len(payload)} bytes, SD snapshot, internal storage with mounted SD PASS"
        )


if __name__ == "__main__":
    test(
        Path(sys.argv[1]).resolve(),
        Path(sys.argv[2]).resolve(),
        "--metadata-variant" in sys.argv[3:],
    )
