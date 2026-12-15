"""ROM-free tests of FAT12 transfers over the public USB Agent messages."""

import struct
import unittest
from unittest.mock import Mock

from emu98_agent import Calculator
from emu98_agent.classpad_usb import Volume


class ClassPadUSBTests(unittest.TestCase):
    def setUp(self) -> None:
        self.media = [bytearray(512) for _ in range(512)]
        mbr, boot = self.media[:2]
        mbr[510:] = boot[510:] = b"\x55\xaa"
        mbr[450] = 1
        struct.pack_into("<II", mbr, 454, 1, 511)
        struct.pack_into("<HBHBHHBH", boot, 11, 512, 1, 1, 2, 16, 511, 248, 2)
        for first in (2, 4):
            self.media[first][:3] = b"\xf8\xff\xff"
        self.agent = Mock(spec=Calculator)
        self.agent.call.side_effect = self.command

    def command(self, method: str, args: dict[str, object]) -> object:
        if method == "usb.enumerate":
            return {"sectors": len(self.media), "sector_bytes": 512}
        index = args["sector"]
        assert isinstance(index, int)
        if method == "usb.read":
            return {"hex": self.media[index].hex()}
        self.assertEqual(method, "usb.write")
        payload = bytes.fromhex(str(args["hex"]))
        self.assertEqual(len(payload), 512)
        self.media[index][:] = payload
        return None

    def test_roundtrip(self) -> None:
        vol = Volume(self.agent)
        data = bytes(range(256)) * 5
        vol.create("CHECK.TXT", data)
        vol.create("EMPTY", b"")
        reopened = Volume(self.agent)
        self.assertEqual(self.media[2:4], self.media[4:6])
        self.assertEqual([e["name"] for e in reopened.entries()], ["CHECK.TXT", "EMPTY"])
        item = reopened.resolve("/check.txt")
        assert item is not None
        self.assertEqual(reopened.contents(item), data)
        with self.assertRaises(FileExistsError):
            reopened.create("Check.Txt", b"")
        with self.assertRaises(ValueError):
            reopened.create("../new", data)
        with self.assertRaises(ValueError):
            reopened.read(512)

    def test_split_fat_entry(self) -> None:
        # Cluster 341 starts at offset 511 and shares its first byte with 340.
        for first in (2, 4):
            self.media[first][:511] = b"\xff" * 511
            self.media[first][511] = 0x0F
        vol = Volume(self.agent)
        vol.create("SPLIT", b"a" * 513)
        self.assertEqual(list(vol.chain(341)), [346, 347])
        self.assertEqual(self.media[2][511] & 15, 15)
        self.assertEqual(self.media[2:4], self.media[4:6])
        self.media[4][6] ^= 1
        with self.assertRaises(ValueError):
            Volume(self.agent).create("NEW", b"x")

    def test_loop(self) -> None:
        self.media[2][3] = 2
        with self.assertRaises(ValueError):
            list(Volume(self.agent).chain(2))
        self.media[1][13] = 0
        with self.assertRaises(ValueError):
            Volume(self.agent)


if __name__ == "__main__":
    unittest.main()
