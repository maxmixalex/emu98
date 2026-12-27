"""Headless verification of the GIII firmware intake and generated skin packages."""

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from itertools import pairwise
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SKINS = {
    "9860-giii",
    "9750-giii",
    "9750-giii-white",
    "9750-giii-pink",
    "graph35e-ii",
    "7400-giii",
    "graph25e-ii",
}


def main() -> None:
    cli = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(temporary)
        # Even an exact-size input must be identified before reading any
        # installer offsets. Failure must leave the destination absent.
        updater = folder / "unknown.exe"
        with updater.open("wb") as update:
            update.truncate(13_983_112)
        dest = folder / "refused-update.bin"
        failed = subprocess.run(
            [sys.executable, ROOT / "tools/extract_giii_371.py", updater, "fx-9860giii", dest],
            text=True,
            capture_output=True,
            timeout=10,
        )
        assert failed.returncode and "Unknown or damaged" in failed.stderr and not dest.exists()
        source, packages = folder / "skins", folder / "packages"
        subprocess.run(
            [sys.executable, str(ROOT / "tools/generate_giii_skins.py"), str(source)], check=True
        )
        subprocess.run(
            [
                sys.executable,
                str(ROOT / "tools/pack_skin.py"),
                str(source),
                str(packages),
                "--library",
            ],
            check=True,
        )
        assert {p.stem for p in packages.glob("*.e98skin")} == SKINS
        lettering = json.loads((ROOT / "tools/giii_lettering.json").read_text(encoding="utf-8"))
        assert "bold:CASIO" not in lettering
        for path in packages.glob("*.e98skin"):
            with zipfile.ZipFile(path) as archive:
                assert set(archive.namelist()) == {"skin.xml", "faceplate.svg"}
                assert archive.testzip() is None
                skin = ET.fromstring(archive.read("skin.xml"))
                svg = ET.fromstring(archive.read("faceplate.svg"))
                assert skin.get("generation") == "GIII"
                assert skin.get("profile") == "giii-sh4a-research"
                assert svg.get("viewBox") == "0 0 320 672"
                keys = list(skin.iter("key"))
                assert len(keys) == len({key.get("id") for key in keys}) == 50
                by_id = {key.attrib["id"]: key for key in keys}
                lcd = skin.find("lcd")
                assert lcd is not None
                glass = tuple(int(lcd.attrib[k]) for k in ("x", "y", "w", "h"))
                active = tuple(int(lcd.attrib[f"active-{k}"]) for k in ("x", "y", "w", "h"))
                assert glass == (38, 70, 244, 141)
                assert active == (46, 83, 228, 114)
                # Physical keys are wider-spaced than the guest's six menu cells.
                centers = [
                    int(by_id[f"F{i}"].attrib["x"]) + int(by_id[f"F{i}"].attrib["w"]) / 2
                    for i in range(1, 7)
                ]
                assert centers[0] == 46 and centers[-1] == 273
                assert all(45 <= b - a <= 46 for a, b in pairwise(centers))
                assert b"CASIO" not in archive.read("faceplate.svg")
                assert svg.find("{http://www.w3.org/2000/svg}defs") is not None
                assert not any(
                    node.tag.endswith(("}text", "}image", "}tspan")) for node in svg.iter()
                )
                assert all(key.get("cap-path") for key in keys)
                assert by_id["SHIFT"].attrib["fill"] == by_id["OPTN"].attrib["fill"]
                assert by_id["ALPHA"].attrib["shift_legend"] == "A-LOCK"
                entry = path.stem in {"7400-giii", "graph25e-ii"}
                french = path.stem.startswith("graph")
                assert by_id["FD"].attrib["shift_legend"] == (
                    "a+b/c↔d/c" if french else "a b/c↔d/c"
                )
                assert by_id["FD"].attrib["label"] == ("F↔D" if entry else "S↔D")
                assert by_id["FRAC"].attrib["label"] == (
                    ("a+b/c" if french else "ab/c") if entry else "□/□"
                )
                assert by_id["FRAC"].attrib["shift_legend"] == ("" if entry else "■□/□")
                assert skin.attrib["exam"] == str(french).lower()
                bounds: list[tuple[int, int, int, int]] = []
                for key in keys:
                    x, y, w, h = (int(key.attrib[field]) for field in ("x", "y", "w", "h"))
                    assert 0 <= x < x + w <= 320 and 240 <= y < y + h <= 672
                    assert key.get("paint") == "artwork"
                    assert not any(
                        x < b and a < x + w and y < d and c < y + h for a, c, b, d in bounds
                    )
                    bounds.append((x, y, x + w, y + h))
        # A synthetic marker qualifies intake only; not a GIII firmware fixture.
        image = bytearray(b"\xff" * 0x800000)
        image[0x20000:0x20008] = b"CASIOWIN"
        rom = folder / "candidate.bin"
        rom.write_bytes(image)
        result = subprocess.run(
            [str(cli), "--identify", str(rom)],
            capture_output=True,
            text=True,
            check=True,
            timeout=10,
        )
        info = json.loads(result.stdout)
        assert info["profile"] == "giii-sh4a-research" and info["execution_supported"] is False
        assert info["observed_signature_offset"] == 0x20000
        assert info["sha256"] == hashlib.sha256(image).hexdigest()
        assert info["boot_sha256"] == info["os_sha256"] == "" and info["os_version"] is None
        rejected = subprocess.run([str(cli), str(rom)], capture_output=True, text=True, timeout=10)
        assert rejected.returncode != 0 and "CASIOWIN" in rejected.stderr
        assert rom.read_bytes() == image
        image[0x20000] = 0
        rom.write_bytes(image)
        rejected = subprocess.run(
            [str(cli), "--identify", str(rom)], capture_output=True, text=True, timeout=10
        )
        assert rejected.returncode != 0
        # Synthetic structured prefixes mirror the observed 03.xx header layout.
        # They are not redistributable stock firmware or boot fixtures.
        for board, first in (("835A", 0x38), ("837A", 0xB8), ("838A", 0xB8)):
            prefix = bytearray(b"\xff" * 0x3B0000)
            prefix[0x300:0x304] = board.encode()
            prefix[0x300] = first
            prefix[0x304:0x308] = b"\x00\x55\xff\xff"
            prefix[0x337] = 2
            prefix[0x338:0x340] = b"CASIOABS"
            prefix[0xFFB0:0xFFBE] = b"2019.0318.1507"
            prefix[0x10000:0x10008] = b"CASIOWIN"
            prefix[0x10020:0x1002A] = b"03.50.0000"
            prefix[0xFFFC:0x10000] = (sum(prefix[:0x300]) + sum(prefix[0x340:0xFFC0])).to_bytes(
                4, "big"
            )
            prefix[0x3AFFF8:0x3AFFFC] = sum(prefix[0x10000:0x3AFFF8]).to_bytes(4, "big")
            for length in (0x10000, 0x3B0000, 0x400000, 0x800000):
                data = prefix[:length].ljust(length, b"\xff")
                rom.write_bytes(data)
                result = subprocess.run(
                    [str(cli), "--identify", str(rom)],
                    capture_output=True,
                    text=True,
                    check=True,
                    timeout=10,
                )
                info = json.loads(result.stdout)
                assert info["profile"] == "giii-sh4a-research"
                assert info["execution_supported"] is (length != 0x10000)
                assert info["image_bytes"] == length and info["observed_board_code"] == board
                assert info["boot_date"] == "2019.0318.1507"
                assert info["boot_sha256"] == hashlib.sha256(data[:0x10000]).hexdigest()
                assert info["boot_checksum"] == "valid"
                assert info["os_checksum"] == ("unknown" if length == 0x10000 else "valid")
                assert info["os_version"] == (None if length == 0x10000 else "03.50.0000")
                assert info["os_sha256"] == (
                    "" if length == 0x10000 else hashlib.sha256(data[0x10000:0x3B0000]).hexdigest()
                )
                automatic = subprocess.run(
                    [str(cli), str(rom)], capture_output=True, text=True, timeout=10
                )
                if length == 0x10000:
                    assert automatic.returncode != 0
                else:
                    assert automatic.returncode == 0, automatic.stderr
                    assert (
                        json.loads(automatic.stdout)["research_port_q_inputs"]
                        == {"835A": 2, "837A": 4, "838A": 6}[board]
                    )
                if length == 0x3B0000:
                    args = [str(cli), "--research-giii", str(rom)]
                    for bits in ("10", "102", "001", "000"):
                        trial = subprocess.run(
                            [*args, "--port-q", bits, "--restart"],
                            capture_output=True,
                            timeout=10,
                        )
                        if board == "837A" and bits == "000":
                            assert trial.returncode == 0, trial.stderr
                            assert json.loads(trial.stdout)["research_port_q_inputs"] == 0
                        else:
                            assert trial.returncode != 0, bits
                    unit = rom.with_name(f"virtual-{board}.bin")
                    create = [str(cli), "--create-giii-image", str(rom), str(unit)]
                    subprocess.run(create, check=True, timeout=10)
                    expected = data[:0xFFD0] + b"EMU98SIM" + data[0xFFD8:]
                    assert unit.read_bytes() == expected.ljust(0x800000, b"\xff")
                    virtual = subprocess.run(
                        [str(cli), str(rom), "--virtual-unit", "--replay", "-"],
                        input="snapshot-base\n",
                        text=True,
                        capture_output=True,
                        check=True,
                        timeout=10,
                    )
                    assert json.loads(virtual.stdout.splitlines()[0])["baseline_sha256"] == (
                        hashlib.sha256(unit.read_bytes()).hexdigest()
                    )
                    wrong = [str(cli), str(rom), "--model", "gii-sh4a-experimental"]
                    assert subprocess.run(wrong, capture_output=True, timeout=10).returncode
                    for offset in (0x400, 0x20000):
                        corrupt = bytearray(data)
                        corrupt[offset] ^= 1
                        rom.write_bytes(corrupt)
                        assert subprocess.run(
                            [cli, rom], capture_output=True, timeout=10
                        ).returncode
                    rom.write_bytes(data)
                    assert subprocess.run(create, capture_output=True, timeout=10).returncode
                    assert rom.read_bytes() == data
                    rom.write_bytes(expected)
                    create[-1] = str(rom.with_name("refused.bin"))
                    assert subprocess.run(create, capture_output=True, timeout=10).returncode
                    assert not Path(create[-1]).exists()
                    rom.write_bytes(data)
                # Construct but do not execute the synthetic firmware.
                # A restart must preserve the selected retail board's straps.
                for option, code, straps in (
                    ("--research-graph35e2", "835A", 0b010),
                    ("--research-fx9750giii", "838A", 0b110),
                    ("--research-fx9860giii", "837A", 0b100),
                ):
                    probe = subprocess.run(
                        [str(cli), option, str(rom), "--restart"],
                        capture_output=True,
                        text=True,
                        timeout=10,
                    )
                    if board == code and length >= 0x3B0000:
                        assert probe.returncode == 0, probe.stderr
                        status = json.loads(probe.stdout)
                        assert status["cycles"] == 0
                        assert status["lcd_dialect"] == "ml9801a-research"
                        assert status["lcd_enable_qualified"] is False
                        assert status["lcd_display_enabled"] is False
                        assert status["research_port_q_inputs"] == straps
                        assert status["usb"]["attached"] is False
                    else:
                        assert probe.returncode != 0
                assert rom.read_bytes() == data
            if board == "835A":
                # Identify the two GIII layouts by their paired descriptors.
                # The GII delta and an isolated first match are insufficient.
                base = 0x88001200
                for delta, paired, expected_count in (
                    (0x2CC, True, 26),
                    (0x3BC, True, 26),
                    (0x2C8, True, 0),
                    (0x2CC, False, 0),
                ):
                    fixture = prefix.copy()
                    words = (base - 0xD0, base - 0xBC, base + delta, base - 0x64, base)
                    struct.pack_into(">5I", fixture, 0x20000, *words)
                    if paired:
                        struct.pack_into(
                            ">5I", fixture, 0x260000, base - 0x64, base, 0x01000000, 0, 0
                        )
                    struct.pack_into(">I", fixture, 0x3AFFF8, sum(fixture[0x10000:0x3AFFF8]))
                    rom.write_bytes(fixture)
                    listing = subprocess.run(
                        [str(cli), "--research-giii", str(rom), "--replay", "-"],
                        input="basic-scalars\n",
                        capture_output=True,
                        text=True,
                        check=True,
                        timeout=10,
                    )
                    entries = json.loads(listing.stdout.splitlines()[0])["variables"]
                    assert len(entries) == expected_count
                    if expected_count:
                        assert entries[0]["address"] == base
                        assert entries[-1]["address"] == base + 25 * 24
            # Native checksums alone cannot qualify a missing OS header.
            broken = prefix.copy()
            broken[0x10000] ^= 1
            broken[0x3AFFF8:0x3AFFFC] = sum(broken[0x10000:0x3AFFF8]).to_bytes(4, "big")
            rom.write_bytes(broken)
            refused = subprocess.run(
                [str(cli), "--research-giii", str(rom)], capture_output=True, text=True, timeout=10
            )
            assert refused.returncode != 0 and "CASIOWIN" in refused.stderr
            prefix[0x20000] ^= 1
            rom.write_bytes(prefix)
            result = subprocess.run(
                [str(cli), "--identify", str(rom)],
                capture_output=True,
                text=True,
                check=True,
                timeout=10,
            )
            assert json.loads(result.stdout)["os_checksum"] == "mismatch"
            for option in (
                "--research-graph35e2",
                "--research-fx9750giii",
                "--research-fx9860giii",
                "--research-giii",
            ):
                rejected = subprocess.run(
                    [str(cli), option, str(rom)],
                    capture_output=True,
                    text=True,
                    timeout=10,
                )
                assert rejected.returncode != 0
    print("GIII intake, structured prefixes, and seven deterministic skin packages passed")


if __name__ == "__main__":
    main()
