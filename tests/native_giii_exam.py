"""Exercise the OS's exam workflow on two disposable, locally initialized units."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path


def run(cli: Path, rom: Path, directory: Path) -> None:
    image = rom.read_bytes()
    unit = directory / "unit.bin"
    subprocess.run([cli, "--create-giii-image", rom, unit], check=True, timeout=30)
    replay = ["disconnect"]

    def wait(millions: int) -> None:
        while millions > 0:
            replay.append(f"wait {min(millions, 50) * 1_000_000}")
            millions -= 50

    def keys(*sequence: str, side: str = "left") -> None:
        for key in sequence:
            replay.append(f"{side} tap {key}")
            wait(17)

    wait(250)
    replay.append("left frame normal")
    keys("1", "7", "3", "STORE", "A", "EXE", "MENU")
    replay.append("left basic-scalars")
    keys("SHIFT", "AC/ON")
    wait(65)
    replay.extend(("left status", "left down COS", "left down 7", "left down AC/ON"))
    # Keep the chord held through the second keyboard scan after wake.
    wait(40)
    replay.append("left release-all")
    wait(30)
    keys("F1", "F2")
    wait(80)
    keys("EXIT")
    wait(185)
    replay.extend(("left frame exam", "left basic-scalars"))
    for _ in range(100):
        wait(3)
        replay.append("left status")
    keys("1", "4", "2", "STORE", "A", "EXE", "MENU")
    replay.append("left basic-scalars")
    exit_replay = [
        line.removeprefix("left ") for line in replay[1:] if not line.startswith("left frame ")
    ]
    exit_replay.extend(("exit-exam", "status", "frame automatic", "basic-scalars"))
    for key in ("E", "F4", "F2"):
        replay.append(f"right tap {key}")
        keys(key)
    keys("F2")
    replay.append("connect")
    keys("F3", "F1", "F1", side="right")
    wait(280)
    replay.append("left frame prompt")
    keys("EXIT")
    wait(225)
    replay.extend(("disconnect", "left frame restored", "left basic-scalars"))
    result = subprocess.run(
        [cli, "--serial-pair", unit, unit, "--replay", "-"],
        input="\n".join(replay) + "\n",
        cwd=directory,
        text=True,
        capture_output=True,
        timeout=750,
    )
    assert result.returncode == 0, result.stderr
    rows = [json.loads(line) for line in result.stdout.splitlines()]
    off, *samples = [row for row in rows if "deep_standby" in row]
    assert off["deep_standby"] and not off["lcd_display_enabled"], off["pc"]
    assert not off["examination_mode"] and all(row["examination_mode"] for row in samples)
    levels = [row["exam_led_level"] for row in samples]
    if image[0x300:0x304] == b"835A":
        assert levels.count(1) > 1 and levels.count(0) > 1, levels
    else:
        assert not any(levels), levels
    values = [row["variables"][0]["value"] for row in rows if "variables" in row]
    assert values[0] == "73" and values[1] in ("0", None) and values[2:] == ["42", "73"], values
    normal, exam, prompt, restored = [
        (directory / f).read_bytes() for f in ("normal", "exam", "prompt", "restored")
    ]
    assert normal == restored and len({normal, exam, prompt}) == 3
    for side in ("left", "right"):
        assert rows[-1][side]["exceptions"] == rows[-1][side]["illegal"] == 0
        assert not any(row.get(side + "_dropped") for row in rows)
    counts = [sum(row.get(key, 0) for row in rows) for key in ("left_to_right", "right_to_left")]
    assert min(counts) > 0 and rom.read_bytes() == image
    auto = subprocess.run(
        [cli, unit, "--replay", "-"],
        input="\n".join(exit_replay) + "\n",
        cwd=directory,
        text=True,
        capture_output=True,
        timeout=350,
    )
    assert auto.returncode == 0, auto.stderr
    automatic = [json.loads(line) for line in auto.stdout.splitlines()]
    assert not [row for row in automatic if "examination_mode" in row][-1]["examination_mode"]
    assert [row["variables"][0]["value"] for row in automatic if "variables" in row] == values
    assert normal == (directory / "automatic").read_bytes()
    print(f"PASS native standby, exam, lamp, LINK exit {counts}, zero drops and A {values}")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="emu98-giii-exam-") as work:
        run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(work))
