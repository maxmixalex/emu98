"""Small generated fixtures: no vendor bytes in the repository."""

import random
import struct
import tempfile
import unittest
import zlib
from pathlib import Path

from classpad_bw_firmware import (
    CFB,
    PACKAGES,
    PVOS,
    RESTORE_OFFSET,
    SZDD,
    decode_resource,
    decode_szdd,
    embedded_msi,
    inspect,
    rcdata,
    recover_resource,
    restore_candidates,
)


def literal_szdd(data: bytes) -> bytes:
    stream = bytearray(SZDD + b"\0" + struct.pack("<I", len(data)))
    for at in range(0, len(data), 8):
        group = data[at : at + 8]
        stream.append((1 << len(group)) - 1)
        stream.extend(group)
    return bytes(stream)


def deflate(data: bytes) -> bytes:
    encoder = zlib.compressobj(wbits=-15)
    return (
        encoder.compress(data) + encoder.flush() + struct.pack("<II", zlib.crc32(data), len(data))
    )


def pe_fixture(payload: bytes) -> bytes:
    data = bytearray(0x400 + len(payload))
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", data, 0x86, 1)
    struct.pack_into("<H", data, 0x94, 0xE0)
    struct.pack_into("<H", data, 0x98, 0x10B)
    struct.pack_into("<I", data, 0x98 + 92, 16)
    struct.pack_into("<II", data, 0x98 + 112, 0x1000, 0x200 + len(payload))
    struct.pack_into("<III", data, 0x178 + 12, 0x1000, 0x200 + len(payload), 0x200)
    for base, key, dest in [(0, 10, 0x80000018), (24, 3070, 0x80000030), (48, 1033, 72)]:
        struct.pack_into("<HII", data, 0x200 + base + 14, 1, key, dest)
    struct.pack_into("<IIII", data, 0x200 + 72, 0x1200, len(payload), 0, 0)
    data[0x400:] = payload
    return bytes(data)


class FirmwareTests(unittest.TestCase):
    def test_installers(self) -> None:
        original = CFB + random.Random(31).randbytes(3031)
        compressed = zlib.compress(original)
        self.assertIsNone(embedded_msi(pe_fixture(b"ordinary resource")))
        for name in PACKAGES:
            header = bytearray(312)
            header[: len(name)] = name
            struct.pack_into("<I4xI8xH", header, 260, 6, len(compressed), 1)
            data = bytearray(b"MZInstallShield\0") + header
            for i, byte in enumerate(compressed):
                j = (i % 1024) % len(name)
                v = byte ^ name[j] ^ (19, 53, 134, 7)[j % 4] ^ 255
                data.append((v >> 4) | ((v & 15) << 4))
            self.assertEqual(embedded_msi(bytes(data)), original)
            packed = data[-len(compressed) :]
            modern = bytearray(b"ISSetupStream\0" + struct.pack("<H30x", 2))
            modern.extend(struct.pack("<II2xI8xH24x", 6, 6, 2, 1))
            modern.extend("ini".encode("utf-16le") + b"ab")
            modern.extend(struct.pack("<II2xI8xH24x", 2 * len(name), 6, len(packed), 1))
            modern.extend(name.decode().encode("utf-16le") + packed)
            self.assertEqual(embedded_msi(bytes(modern)), original)
            for bad in (
                modern[:-1],
                modern[:47],
                data[:-1],
                data + header,
                data[:-1] + bytes([data[-1] ^ 1]),
            ):
                with self.assertRaises((ValueError, zlib.error)):
                    embedded_msi(bytes(bad))

    def test_szdd(self) -> None:
        original = PVOS + b"\0" * 100
        packed = literal_szdd(original)
        self.assertEqual(decode_szdd(packed), original)
        repeated = SZDD + b"\0" + struct.pack("<I", 5) + b"\x01A\xf0\xf1"
        self.assertEqual(decode_szdd(repeated), b"AAAAA")
        for broken in (
            packed[:-1],
            packed + b"\0",
            repeated[:-1],
            repeated[:10] + struct.pack("<I", 4) + repeated[14:],
        ):
            with self.assertRaises(ValueError):
                decode_szdd(broken)

    def test_deflate(self) -> None:
        original = b"\x12\x34" * 2048
        packed = deflate(original)
        self.assertEqual(decode_resource(packed), original)
        for broken in (
            packed[:-1],
            packed + b"\0",
            packed[:-8] + b"\0" * 4 + packed[-4:],
            packed[:-4] + b"\0" * 4,
        ):
            with self.assertRaises(ValueError):
                decode_resource(broken)

    def test_missing_resource_byte(self) -> None:
        original = random.Random(42).randbytes(20000)
        intact = deflate(original)
        byte = intact[RESTORE_OFFSET]
        omitted = intact[:RESTORE_OFFSET] + intact[RESTORE_OFFSET + 1 :]
        wrong = byte ^ 0xFF
        with self.assertRaises((ValueError, zlib.error)):
            decode_resource(omitted)
        self.assertEqual(recover_resource(omitted, (wrong, byte)), (original, byte))
        self.assertEqual(recover_resource(intact, (wrong, byte)), (original, None))
        with self.assertRaises(ValueError):
            recover_resource(omitted, (wrong,))
        # Add a separate executable PE section carrying generated x86 constants.
        pe = bytearray(pe_fixture(omitted))
        start = len(pe)
        opcode = b"\xc6\x86\xf6\x2f\0\0" + bytes([byte]) + b"\x51\x81\xc6\xf7\x2f\0\0"
        pe.extend(opcode)
        struct.pack_into("<H", pe, 0x86, 2)
        section = 0x178 + 40
        struct.pack_into(
            "<8sIIIIIIHHI",
            pe,
            section,
            b".text",
            len(opcode),
            0x8000,
            len(opcode),
            start,
            0,
            0,
            0,
            0,
            0x60000020,
        )
        self.assertEqual(restore_candidates(bytes(pe)), (byte,))
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "update.dll"
            source.write_bytes(pe)
            dest = Path(work) / "decoded"
            self.assertEqual(inspect(source, dest), 0)
            self.assertEqual((dest / "rc3070-1033.bin").read_bytes(), original)
        struct.pack_into("<I", pe, section + 36, 0x40000040)
        self.assertEqual(restore_candidates(bytes(pe)), ())

    def test_pe_and_output(self) -> None:
        packed = deflate(b"test firmware")
        pe = pe_fixture(packed)
        self.assertEqual(list(rcdata(pe)), [(3070, 1033, packed)])
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            source = root / "update.dll"
            source.write_bytes(pe)
            dest = root / "result"
            self.assertEqual(inspect(source, dest), 0)
            self.assertEqual((dest / "rc3070-1033.bin").read_bytes(), b"test firmware")
            source.write_bytes(pe_fixture(packed[:-4] + b"\0" * 4))
            self.assertEqual(inspect(source, root / "bad"), 1)
            self.assertFalse((root / "bad").exists())
        with self.assertRaises(ValueError):
            list(rcdata(pe[:-1]))


if __name__ == "__main__":
    unittest.main()
