"""Opt-in original SH4A MEMORY application SDHC round trip.

The file-backed card is sparse; the independent FAT32 reader only reads the
necessary sectors. A prefix fixture is initialized in a disposable copy.
No firmware repair or validation bypass is performed by this test.
"""

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


def digest(path: Path) -> bytes:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").digest()


def read_fat32(path: Path, name: bytes) -> bytes:
    with path.open("rb") as stream:

        def read(offset: int, length: int) -> bytes:
            stream.seek(offset)
            data = stream.read(length)
            assert len(data) == length
            return data

        mbr = read(0, 512)
        assert mbr[510:512] == b"\x55\xaa"
        boot = int.from_bytes(mbr[454:458], "little") * 512
        bpb = read(boot, 512)
        assert bpb[82:90] == b"FAT32   " and bpb[11:13] == b"\x00\x02"
        cluster_bytes = bpb[13] * 512
        fat_count = bpb[16]
        fat = boot + int.from_bytes(bpb[14:16], "little") * 512
        fat_size = int.from_bytes(bpb[36:40], "little") * 512
        data_start = fat + fat_count * fat_size
        root_cluster = int.from_bytes(bpb[44:48], "little")
        assert cluster_bytes > 0 and fat_count == 2

        def chain(start: int, limit: int) -> list[bytes]:
            result: list[bytes] = []
            seen: set[int] = set()
            cluster = start
            while cluster < 0x0FFFFFF8:
                assert 2 <= cluster < fat_size // 4 and cluster not in seen
                assert len(result) < limit
                seen.add(cluster)
                result.append(read(data_start + (cluster - 2) * cluster_bytes, cluster_bytes))
                entry = read(fat + cluster * 4, 4)
                assert entry == read(fat + fat_size + cluster * 4, 4)
                cluster = int.from_bytes(entry, "little") & 0x0FFFFFFF
            return result

        root = b"".join(chain(root_cluster, 64))
        for i in range(0, len(root), 32):
            entry = root[i : i + 32]
            if entry[0] == 0:
                break
            if entry[:11].upper() != name or entry[11] & 0x18:
                continue
            high = int.from_bytes(entry[20:22], "little")
            low, size = struct.unpack_from("<HI", entry, 26)
            count = (size + cluster_bytes - 1) // cluster_bytes
            assert 0 < size <= 65536
            payload = b"".join(chain(high << 16 | low, count))
            assert len(payload) == count * cluster_bytes
            return payload[:size]
        raise AssertionError("Native FAT32 directory does not contain test file")


def test(executable: Path, rom: Path) -> None:
    original = rom.read_bytes()
    assert len(original) in (0x270000, 0x400000)
    prefix = original[:0x250000]
    assert sum(prefix[:0x300]) + sum(prefix[0x340:0xFFC0]) == int.from_bytes(
        prefix[0xFFFC:0x10000], "big"
    )
    assert sum(prefix[0x10000:0x24FFF8]) == int.from_bytes(prefix[0x24FFF8:0x24FFFC], "big")
    name = "E98HC.G1L"
    short_name = b"E98HC   G1L"
    payload = bytes((i * 53 + 17) % 256 for i in range(8193))
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)

        def cli(args: list[str], script: list[str] | None = None) -> list[dict[str, Any]]:
            result = subprocess.run(
                [str(executable), *args, *(["--replay", "-"] if script is not None else [])],
                input="\n".join(script) + "\n" if script is not None else None,
                cwd=folder,
                capture_output=True,
                text=True,
                timeout=120,
                check=False,
            )
            assert result.returncode == 0, result.stderr
            records = [json.loads(line) for line in result.stdout.splitlines()]
            if script is not None:
                for state in records:
                    if "pc" in state:
                        assert state["illegal"] == state["exceptions"] == 0
            return records

        def keys(*sequence: str, wait: int = 3_000_000) -> list[str]:
            return [command for key in sequence for command in (f"tap {key}", f"wait {wait}")]

        # Use the normal compatibility NOR backend. Strict NOR currently
        # reports the original driver's unexpected write to flash offset 0xc.
        # This test does not hide that failure or disable a production check.
        (folder / "archive.bin").write_bytes(original.ljust(0x400000, b"\xff"))
        boot = "archive.bin"
        # Archive fixtures with an erased factory identity can enter diagnostics
        # on cold boot. Use the original EXIT key, not a firmware modification.
        cold_menu = keys("EXIT", wait=15_000_000) if len(original) == 0x270000 else []
        if len(original) == 0x270000:
            cli(
                [boot],
                [
                    "wait 25000000",
                    *keys("F6", wait=150_000_000),
                    *keys("EXE", "MENU", "EXIT", wait=15_000_000),
                    "flash-save initialized.bin",
                ],
            )
            boot = "initialized.bin"
        if len(original) == 0x400000:
            catalog = cli([boot], ["wait 30000000", "storage-list"])[0]
            assert not any(entry["name"].upper() == name for entry in catalog["entries"])
        for image in ("source.img", "return.img"):
            cli(["--create-sd-image", "4096", image])
        (folder / name).write_bytes(payload)
        cli(["--sd-edit", "source.img", "import", name, name])
        assert read_fat32(folder / "source.img", short_name) == payload
        source_hash = digest(folder / "source.img")
        state = cli(
            [boot, "--sd-file-ro", "source.img"],
            [
                "wait 30000000",
                *cold_menu,
                *keys("MENU"),
                *keys("F", wait=12_000_000),
                *keys("F3", wait=250_000_000),
                *keys("F1", "F2", "2", "EXE"),
                "wait 20000000",
                "flash-save copied.bin",
            ],
        )[-1]
        assert state["sd"]["high_capacity"] and state["sd"]["sectors_read"] > 0
        assert state["sd"]["sectors_written"] == 0
        assert digest(folder / "source.img") == source_hash
        assert (folder / "copied.bin").read_bytes()[: len(prefix)] == prefix
        # A freshly initialized prefix has an empty internal filesystem. The
        # test file is therefore the first row after a successful native copy.
        # On a complete owned ROM, independently export the internal copy via
        # the native storage API and find its position among existing files.
        index = 0
        if len(original) == 0x400000:
            catalog = cli(["copied.bin"], ["wait 30000000", "storage-list"])[0]
            paths = [entry["name"] for entry in catalog["entries"] if entry["name"].upper() == name]
            assert len(paths) == 1
            cli(["copied.bin"], ["wait 30000000", f"storage-export {paths[0]} readback.bin"])
            assert (folder / "readback.bin").read_bytes() == payload
            entries = catalog["entries"]
            root_items = sorted(
                (0, item["directory"].upper())
                for item in entries
                if not item["name"] and "/" not in item["directory"]
            ) + sorted((1, item["name"].upper()) for item in entries if not item["directory"])
            index = root_items.index((1, name))
        state = cli(
            ["copied.bin", "--sd-file", "return.img"],
            [
                "wait 30000000",
                *cold_menu,
                *keys("MENU"),
                *keys("F", wait=12_000_000),
                *keys("F2"),
                *keys(*(["DOWN"] * index)),
                *keys("F1", "F2"),
                *keys("2", wait=250_000_000),
                *keys("EXE", wait=30_000_000),
                "sd-flush",
            ],
        )[-1]
        assert state["sd"]["high_capacity"] and state["sd"]["sectors_written"] > 0
        assert read_fat32(folder / "return.img", short_name) == payload
        assert rom.read_bytes() == original
        print(f"{rom.name}: original SH4A FAT32 4 GiB read/write {len(payload)} bytes PASS")


if __name__ == "__main__":
    test(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
