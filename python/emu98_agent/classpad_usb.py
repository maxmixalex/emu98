"""FAT12 transfer tool for the emu98 cp-bw virtual ClassPad USB Flash device."""

import argparse
import datetime
import hashlib
import json
import re
import struct
from collections.abc import Iterator
from pathlib import Path
from typing import TypedDict

from emu98_agent.client import Calculator, object_record, uint


class Entry(TypedDict):
    name: str
    directory: bool
    bytes: int
    cluster: int


def u16(data: bytes | bytearray, i: int) -> int:
    return int.from_bytes(data[i : i + 2], "little")


def u32(data: bytes | bytearray, i: int) -> int:
    return int.from_bytes(data[i : i + 4], "little")


class Volume:
    """FAT12 volume backed only by the active Agent USB session.

    Use a private virtual flash and export it only after a successful
    operation. An interrupted transfer may leave the session half-written.
    """

    def __init__(self, calc: Calculator) -> None:
        self.calc = calc
        self.blocks: dict[int, bytes] = {}
        self.accessed: set[int] = set()
        self.limit = uint(object_record(calc.call("usb.enumerate", {}))["sectors"], 65536, 1)
        mbr = self.read(0)
        start = u32(mbr, 454)
        boot = self.read(start)
        self.cluster_size = boot[13]
        self.fat = start + u16(boot, 14)
        self.fat_size = u16(boot, 22)
        self.root = self.fat + boot[16] * self.fat_size
        self.data = self.root + (u16(boot, 17) + 15) // 16
        if (
            mbr[450] != 1
            or mbr[510:] != b"\x55\xaa"
            or boot[510:] != b"\x55\xaa"
            or u16(boot, 11) != 512
            or not self.cluster_size
            or self.cluster_size & (self.cluster_size - 1)
            or not start < self.fat < self.root < self.data < self.limit
            or u16(boot, 19) + start != self.limit
        ):
            raise ValueError("Expected the ClassPad FAT12 partition")
        self.clusters = (self.limit - self.data) // self.cluster_size
        if self.clusters >= 4085 or (self.clusters + 2) * 3 > self.fat_size * 1024:
            raise ValueError("Invalid FAT12 geometry")

    def read(self, sector: int) -> bytes:
        if not 0 <= sector < self.limit:
            raise ValueError("Sector outside partition")
        if sector not in self.blocks:
            payload = object_record(self.calc.call("usb.read", {"sector": sector}))["hex"]
            if not isinstance(payload, str):
                raise ValueError("Invalid USB data")
            data = bytes.fromhex(payload)
            self.accessed.add(sector)
            if len(data) != 512:
                raise ValueError("Short READ(10)")
            self.blocks[sector] = data
        return self.blocks[sector]

    def write(self, sector: int, data: bytes | bytearray) -> None:
        if len(data) != 512 or sector < self.fat or sector >= self.limit:
            raise ValueError("Invalid target sector")
        self.calc.call("usb.write", {"sector": sector, "hex": data.hex()})
        self.blocks.pop(sector, None)
        if self.read(sector) != data:
            raise RuntimeError(f"Readback mismatch at sector {sector}")

    def create(self, name: str, data: bytes) -> None:
        if len(data) > self.clusters * self.cluster_size * 512:
            raise ValueError("File exceeds volume size")
        if not name.isascii():
            raise ValueError("Use an ASCII filename")

        name = name.removeprefix("/").upper()
        if not re.fullmatch(r"[A-Z0-9_]{1,8}(?:\.[A-Z0-9_]{1,3})?", name):
            raise ValueError("Use one ASCII 8.3 root filename")
        if self.root != self.fat + self.fat_size * 2 or self.fat_size > 32:
            raise ValueError("Expected two compact FAT copies")
        if any(e["name"].upper() == name for e in self.entries()):
            raise FileExistsError(name)
        first_free = next(
            (
                (sec, i)
                for sec in range(self.root, self.data)
                for i in range(0, 512, 32)
                if self.read(sec)[i] == 0
            ),
            None,
        )
        if first_free is None:
            raise ValueError("Root full")
        sec, offset = first_free
        directory = bytearray(self.read(sec))
        if offset and directory[offset - 21] == 0x0F:
            raise ValueError("Trailing long-name record")
        fat = bytearray()
        for i in range(self.fat_size):
            one = self.read(self.fat + i)
            if one != self.read(self.fat + self.fat_size + i):
                raise ValueError("FAT copies disagree")
            fat.extend(one)

        def free(cluster: int) -> bool:
            value = u16(fat, cluster * 3 // 2)
            return (value >> (4 if cluster % 2 else 0)) & 4095 == 0

        size = 512 * self.cluster_size
        required = (len(data) + size - 1) // size
        available = [i for i in range(2, self.clusters + 2) if free(i)][:required]
        if len(available) != required:
            raise ValueError("Insufficient free clusters")
        old = fat[:]
        for i, c in enumerate(available):
            target = available[i + 1] if i + 1 < required else 0xFFF
            shift = 4 if c % 2 else 0
            pos = c * 3 // 2
            value = (u16(fat, pos) & ~(0xFFF << shift)) | (target << shift)
            struct.pack_into("<H", fat, pos, value)
            block = data[i * size : (i + 1) * size].ljust(size, b"\0")
            for j in range(self.cluster_size):
                dest = self.data + (c - 2) * self.cluster_size + j
                self.write(dest, block[512 * j : 512 * (j + 1)])
        for i in range(self.fat_size):
            block = bytes(fat[i * 512 : (i + 1) * 512])
            if old[i * 512 : (i + 1) * 512] != block:
                for base in (self.fat + self.fat_size, self.fat):
                    self.write(base + i, block)
        entry = bytearray(32)
        stem, _, ext = name.partition(".")
        entry[:11] = (stem.ljust(8) + ext.ljust(3)).encode("ascii")
        entry[11] = 0x20
        now = datetime.datetime.now()
        date = (now.year - 1980) << 9 | now.month << 5 | now.day
        time = now.hour << 11 | now.minute << 5 | now.second // 2
        struct.pack_into("<HHH", entry, 14, time, date, date)
        struct.pack_into(
            "<HHHI", entry, 22, time, date, available[0] if available else 0, len(data)
        )
        directory[offset : offset + 32] = entry
        if offset < 480:
            directory[offset + 32] = 0
        elif sec + 1 < self.data and self.read(sec + 1)[0]:
            raise ValueError("Expected a free directory terminator")
        self.write(sec, directory)
        self.blocks.clear()
        saved = self.resolve(name)
        if not saved or self.contents(saved) != data:
            raise RuntimeError("File verification failed")

    def chain(self, cluster: int) -> Iterator[int]:
        seen = set()
        while cluster < 0xFF8:
            if not 2 <= cluster < self.clusters + 2 or cluster in seen:
                raise ValueError("Broken FAT chain")
            seen.add(cluster)
            first = self.data + (cluster - 2) * self.cluster_size
            yield from range(first, first + self.cluster_size)
            pos = cluster * 3 // 2
            pair = self.read(self.fat + pos // 512)[pos % 512]
            pos += 1
            pair |= self.read(self.fat + pos // 512)[pos % 512] << 8
            cluster = (pair >> 4 if cluster & 1 else pair) & 4095

    def entries(self, directory: int | None = None) -> Iterator[Entry]:
        sectors = range(self.root, self.data) if directory is None else self.chain(directory)
        for sector in sectors:
            data = self.read(sector)
            for pos in range(0, 512, 32):
                entry = data[pos : pos + 32]
                if not entry[0]:
                    return
                if entry[0] in (0xE5, 46) or entry[11] & 8:
                    continue
                base = entry[:8].decode("cp437").rstrip()
                ext = entry[8:11].decode("cp437").rstrip()
                yield {
                    "name": base + ("." + ext if ext else ""),
                    "directory": bool(entry[11] & 16),
                    "bytes": u32(entry, 28),
                    "cluster": u16(entry, 26),
                }

    def resolve(self, name: str) -> Entry | None:
        current: Entry | None = None
        for part in name.strip("/").split("/"):
            if not part:
                continue
            if current is not None and not current["directory"]:
                raise NotADirectoryError(part)
            rows = self.entries(current["cluster"] if current else None)
            matches = [entry for entry in rows if entry["name"].casefold() == part.casefold()]
            if len(matches) != 1:
                raise FileNotFoundError(part)
            current = matches[0]
        return current

    def contents(self, entry: Entry) -> bytes:
        if not entry["bytes"]:
            return b""
        buf = bytearray()
        for sector in self.chain(entry["cluster"]):
            buf.extend(self.read(sector))
            if len(buf) >= entry["bytes"]:
                return bytes(buf[: entry["bytes"]])
        raise ValueError("Incomplete file")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--path", default="/", help="Guest path in FAT short names")
    parser.add_argument("--out", type=Path, help="New local output when reading a file")
    parser.add_argument("--screens", type=Path, help="New folder for actual guest screenshots")
    parser.add_argument("--put", type=Path, help="Create a new 8.3 file in the root")
    parser.add_argument(
        "--save-flash", type=Path, help="New virtual flash image after a successful put"
    )
    args = parser.parse_args()
    if bool(args.put) != bool(args.save_flash) or (args.put and args.out):
        parser.error("Use --put with --save-flash only")
    if args.save_flash and args.save_flash.exists():
        raise FileExistsError(args.save_flash)
    if args.put and not args.put.is_file():
        parser.error("Expected a regular source file")
    if args.screens:
        args.screens.mkdir()

    def capture(name: str) -> None:
        if args.screens:
            (args.screens / (name + ".png")).write_bytes(calc.capture())

    with Calculator(
        args.image.resolve(), executable=args.exe.resolve(), model="classpad-330-plus", timeout=360
    ) as calc:
        calc.setup_classpad()
        calc.touch(34, 38)
        calc.run(29_600_000)
        calc.call("usb.connect", {"attached": True})
        calc.run(45_000_000)
        capture("1-connect")
        calc.touch(75, 104)
        calc.run(50_000_000)
        calc.run(5_000_000)
        capture("2-usb-flash")
        vol = Volume(calc)
        try:
            if args.put:
                with args.put.open("rb") as source:
                    vol.create(args.path, source.read(vol.limit * 512 + 1))
            item = vol.resolve(args.path)
            report: dict[str, object] = {
                "path": args.path,
                "sectors": vol.limit,
                "root_sector": vol.root,
                "sectors_per_cluster": vol.cluster_size,
            }
            if item is None or item["directory"]:
                if args.out:
                    raise IsADirectoryError(args.path)
                report["entries"] = list(vol.entries(item["cluster"] if item else None))
            else:
                data = vol.contents(item)
                report["file"] = item
                report["sha256"] = hashlib.sha256(data).hexdigest()
                if args.out:
                    with args.out.open("xb") as output:
                        output.write(data)
            report["sectors_read"] = sorted(vol.accessed)
        finally:
            calc.call("usb.eject", {})
            calc.run(50_000_000)
            calc.call("usb.connect", {"attached": False})
            status = calc.run(25_000_000)
            capture("3-ejected")
        after_eject = {k: status[k] for k in ("usb_ready", "usb_attached", "illegal", "exceptions")}
        report["after_eject"] = after_eject
        if any(after_eject.values()):
            raise RuntimeError("USB did not shut down cleanly")
        if args.save_flash:
            calc.call("flash.save", {"path": args.save_flash.resolve()})
        print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
