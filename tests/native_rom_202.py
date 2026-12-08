"""Owned 2.02 regression; never publish the ROM, private catalog or LCD contents."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def test(executable: str, rom: Path) -> None:
    original = rom.read_bytes()
    identity = json.loads(subprocess.check_output([executable, "--identify", str(rom)], text=True))
    assert identity["os_version"] == "02.02.0201"
    assert identity["reference_bootcode"] and not identity["reference_os"]
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)

        def run(image: Path, script: list[str], *, timed: bool = False) -> list[dict[str, Any]]:
            args = [executable, str(image)]
            if timed:
                args.append("--nor-timed")
            result = subprocess.run(
                [*args, "--replay", "-"],
                cwd=work,
                input="\n".join(script) + "\n",
                text=True,
                capture_output=True,
                timeout=50,
                check=False,
            )
            assert result.returncode == 0, "2.02 guest execution failed"
            return [json.loads(line) for line in result.stdout.splitlines()]

        script = ["wait 25000000", "frame menu.raw"]
        for key in ("EXE", "2", "+", "3", "EXE"):
            script.extend((f"tap {key}", "wait 12000000"))
        script.append("frame result.raw")
        for key in (
            "MENU",
            "DOWN",
            "DOWN",
            "DOWN",
            "RIGHT",
            "EXE",
            "MENU",
            "RIGHT",
            "RIGHT",
            "EXE",
            "F4",
        ):
            script.extend((f"tap {key}", "wait 12000000"))
        script.extend(("frame version.raw", "status"))
        state = run(rom, script)[-1]
        assert state["illegal"] == state["exceptions"] == 0
        assert (
            digest((work / "menu.raw").read_bytes())
            == "e93b627753fc1104e20cf63d43ed00fb29cc27c63456db6f7e16e6d4d6aef665"
        )
        assert (
            digest((work / "result.raw").read_bytes())
            == "a13de1945f85423a67fe8cf9e9a53de2380ebacdd0044629740d3040222d4aac"
        )
        # Installed add-ins can change the remaining lines of this screen.
        assert (
            digest((work / "version.raw").read_bytes()[:384])
            == "033a45ed1d74c838fdfa2cac9c0bbbf5eb81e7e0c5bc5117d73cbfaa31cac161"
        )
        catalog = run(
            rom,
            [
                "wait 25000000",
                "snapshot-save before.state",
                "storage-list",
                "snapshot-save after.state",
            ],
        )[0]
        assert (work / "before.state").read_bytes() == (work / "after.state").read_bytes()
        assert all(entry["name"].upper() != "E98TEST.BIN" for entry in catalog["entries"])
        sample = bytes((i * 53 + 17) % 256 for i in range(777))
        (work / "input.bin").write_bytes(sample)
        staged = work / "staged.bin"
        state = run(
            rom,
            [
                "usb-enable",
                "wait 25000000",
                "usb-connect on",
                "wait 20000000",
                "tap F1",
                "wait 12000000",
                "usb-enumerate",
                "usb-put E98TEST.BIN input.bin",
                "usb-end",
                "usb-connect off",
                "wait 20000000",
                "flash-save staged.bin",
                "status",
            ],
            timed=True,
        )[-1]
        assert state["illegal"] == state["exceptions"] == 0
        assert staged.read_bytes()[:0x250000] == original[:0x250000]
        catalog = run(
            staged,
            [
                "wait 25000000",
                "snapshot-save staged-before.state",
                "storage-list",
                "storage-export E98TEST.BIN output.bin",
                "snapshot-save staged-after.state",
            ],
        )[0]
        assert any(
            entry["name"] == "E98TEST.BIN" and entry["size"] == 777 for entry in catalog["entries"]
        )
        assert (work / "output.bin").read_bytes() == sample
        assert (work / "staged-before.state").read_bytes() == (
            work / "staged-after.state"
        ).read_bytes()
    assert rom.read_bytes() == original
    print("2.02: boot, calculation, version, isolated catalog and 777-byte export passed")


if __name__ == "__main__":
    test(str(Path(sys.argv[1]).resolve()), Path(sys.argv[2]).resolve())
