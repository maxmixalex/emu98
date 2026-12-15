"""Run two unmodified LINK applications and compare the transferred PRGM record."""

import json
import subprocess
import sys
from pathlib import Path


def run(cli: Path, sender: Path, receiver: Path) -> None:
    replay = ["disconnect", *(["wait 50000000"] * 4), "left tap EXIT", "right tap EXIT"]
    replay.extend(["wait 40000000"] * 3)
    replay.append("right basic-programs")
    # Create D through the native editor. SIN is D in the name entry field.
    for key in [
        "B",
        "F3",
        "SIN",
        "EXE",
        "1",
        "STORE",
        "A",
        "EXE",
        "2",
        "STORE",
        "B",
        "EXE",
        "A",
        "+",
        "B",
        "STORE",
        "C",
        "EXE",
        "EXIT",
        "MENU",
    ]:
        replay.extend((f"left tap {key}", "wait 20000000"))
    for key in ("E", "F4", "F2"):
        replay.extend((f"left tap {key}", f"right tap {key}", "wait 25000000"))
    replay.extend(("right tap F2", "connect"))
    for key in ("F1", "F1", "F1", "DOWN", "EXE", "F1", "F6", "F1"):
        replay.extend((f"left tap {key}", "wait 25000000"))
    replay.extend(["wait 45000000"] * 6)
    replay.extend(("disconnect", "left basic-programs", "right basic-programs"))
    result = subprocess.run(
        [cli, "--serial-pair", sender, receiver, "--replay", "-"],
        input="\n".join(replay) + "\n",
        text=True,
        capture_output=True,
        timeout=540,
    )
    assert result.returncode == 0, result.stderr
    rows = [json.loads(line) for line in result.stdout.splitlines()]
    before, sent, received = [row["programs"] for row in rows if "programs" in row]
    assert before == [] and len(sent) == len(received) == 1
    assert sent[0]["name"] == received[0]["name"] == "D"
    assert sent[0]["digest"] == received[0]["digest"]
    assert [s["text"] for s in received[0]["statements"]] == ["1->A", "2->B", "A+B->C"]
    for side in ("left", "right"):
        assert rows[-1][side]["exceptions"] == rows[-1][side]["illegal"] == 0
        assert not any(row.get(side + "_dropped") for row in rows)
    counts = [sum(row.get(key, 0) for row in rows) for key in ("left_to_right", "right_to_left")]
    assert min(counts) > 0
    print(f"PASS native LINK D {counts}, zero drops, identical program digests")


if __name__ == "__main__":
    run(*(Path(arg).resolve() for arg in sys.argv[1:4]))
