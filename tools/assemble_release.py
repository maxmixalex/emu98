"""Assemble the same-run CI artifacts for a draft release without rebuilding."""

import argparse
import hashlib
import re
import shutil
import tarfile
import zipfile
from pathlib import Path


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def verify_build(raw: str, commit: str, version: str) -> None:
    lines = raw.splitlines()
    require(f"Commit: {commit}" in lines, "Artifact commit does not match release commit")
    require(f"Version: {version}" in lines, "Artifact version does not match release version")
    fields = {"Commit", "Version", "Target", "Qt", "glibc ABI", "libstdc++ ABI"}
    require(
        all(k in fields and v for k, _, v in (line.partition(": ") for line in lines)),
        "BUILD.txt must contain build metadata only",
    )


def verify_cli(archive: Path, commit: str, version: str) -> None:
    with tarfile.open(archive, "r:gz") as tar:
        for name in (
            "LICENSE",
            "cli-reference.md",
            "licenses/emuCasioCalc.txt",
            "licenses/casio-cg50.txt",
            "licenses/Cahute-CeCILL-2.1.txt",
        ):
            require(tar.getmember(f"./{name}").isfile(), f"Missing regular file: {name}")
        cli = tar.getmember("./emu98-cli")
        require(
            cli.isfile() and bool(cli.mode & 0o111), "CLI executable is missing or not executable"
        )
        info = tar.extractfile("./BUILD.txt")
        if info is None:
            raise ValueError("Missing BUILD.txt")
        with info:
            verify_build(info.read(4096).decode("ascii"), commit, version)


def verify_windows(windows: Path) -> None:
    expected = {
        "emu98-qt.exe",
        "emu98-cli.exe",
        "BUILD.txt",
        "LICENSE",
        "NOTICES.zip",
        "data",
        "resources",
        "runtime",
    }
    require({p.name for p in windows.iterdir()} == expected, "Unexpected Windows package layout")
    for name in (
        "emu98-qt.exe",
        "emu98-cli.exe",
        "runtime/emu98-ui.dll",
        "runtime/ty.exe",
        "runtime/libusb-1.0.dll",
        "runtime/platforms/qwindows.dll",
        "runtime/platforms/qoffscreen.dll",
        "runtime/styles/qmodernwindowsstyle.dll",
        "runtime/sqldrivers/qsqlite.dll",
        "runtime/Qt6Core.dll",
        "runtime/Qt6Gui.dll",
        "runtime/Qt6Widgets.dll",
        "runtime/Qt6Svg.dll",
        "runtime/Qt6Sql.dll",
        "runtime/Qt6Help.dll",
        "resources/manual.qch",
        "resources/rom-dumper/E98DUMP-NATIVE.G1A",
        "resources/rom-dumper/E98DUMP.G1A",
        "data/layouts/01-calculator.e98layout",
        "data/editor/01-light.e98editor",
        "data/editor/02-dark.e98editor",
        "data/editor/03-paper.e98editor",
        "data/hotkey/fx-9860.e98hotkey",
        "data/hotkey/fx-9860-slim.e98hotkey",
        "data/hotkey/fx-fd10.e98hotkey",
        "data/lcds/01-classic-green.e98lcd",
        "data/skins/fx9860gii.e98skin",
        "data/macro/01-examination.e98macro",
        "LICENSE",
    ):
        require((windows / name).is_file(), f"Missing Windows package file: {name}")
    require(
        {p.name for p in (windows / "data").iterdir()}
        == {"layouts", "lcds", "skins", "macro", "editor", "hotkey"},
        "Unexpected data directory entry",
    )
    require(
        {p.name for p in (windows / "resources").iterdir()} == {"manual.qch", "rom-dumper"},
        "Unexpected resources directory entry",
    )
    require(
        {p.name for p in (windows / "resources/rom-dumper").iterdir()}
        == {"E98DUMP.G1A", "E98DUMP-NATIVE.G1A"},
        "Unexpected ROM companion",
    )
    with zipfile.ZipFile(windows / "NOTICES.zip") as notices:
        require(notices.testzip() is None, "Damaged third-party notices")
        for name in (
            "qtbase/LGPL-3.0-only.txt",
            "qtsvg/LGPL-3.0-only.txt",
            "qttools/LGPL-3.0-only.txt",
            "libusb/COPYING",
            "ty/LICENSE",
            "libusb/libusb-1.0.30.tar.bz2",
            "SOURCE.txt",
        ):
            require("notices/" + name in notices.namelist(), f"Missing notice: {name}")


def assemble(source: Path, destination: Path, commit: str, version: str) -> None:
    require(re.fullmatch(r"[0-9a-f]{40}", commit) is not None, "Invalid commit SHA")
    require(re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version) is not None, "Invalid version")
    prefix = f"Emu98-{version}"
    archive = source / "emu98-source-checkpoint" / "emu98-source.zip"
    with zipfile.ZipFile(archive) as zipped:
        require(zipped.comment == commit.encode("ascii"), "Source archive commit mismatch")
        require(zipped.testzip() is None, "Corrupt source archive")
        for size in (16, 32, 64, 128):
            name = f"emu98/frontend/qt/icons/emu98-{size}.png"
            require(zipped.read(name).startswith(b"\x89PNG\r\n\x1a\n"), f"Missing PNG data: {name}")
    windows = source / f"{prefix}-Windows-x64"
    verify_build((windows / "BUILD.txt").read_text(encoding="utf-8-sig"), commit, version)
    verify_windows(windows)
    wheel = source / f"{prefix}-Python" / f"emu98_agent-{version}-py3-none-any.whl"
    with zipfile.ZipFile(wheel) as agent:
        require("emu98_agent/client.py" in agent.namelist(), "Missing Python client")
        require(agent.testzip() is None, "Damaged Python wheel")
    qt_sources = []
    for module in ("qtbase", "qtsvg", "qttools"):
        qt_source = source / f"{module}-source-6.8.3" / f"{module}-source-6.8.3.tar.gz"
        with tarfile.open(qt_source, "r:gz") as tar:
            require(
                tar.getmember(f"{module}/LICENSES/LGPL-3.0-only.txt").isfile(), "Missing Qt license"
            )
            require(tar.getmember(f"{module}/CMakeLists.txt").isfile(), f"Missing {module} source")
        qt_sources.append(qt_source)
    cli_archives = []
    for host in ("Linux", "macOS"):
        matches = sorted(source.glob(f"{prefix}-CLI-{host}-*/{prefix}-CLI-{host}-*.tar.gz"))
        require(len(matches) == 1, f"Expected exactly one {host} CLI archive")
        verify_cli(matches[0], commit, version)
        cli_archives.append(matches[0])

    destination.mkdir(parents=True, exist_ok=False)
    shutil.copyfile(archive, destination / f"{prefix}-source.zip")
    shutil.copyfile(wheel, destination / wheel.name)
    for qt_source in qt_sources:
        shutil.copyfile(qt_source, destination / qt_source.name)
    for path in cli_archives:
        shutil.copyfile(path, destination / path.name)
    with zipfile.ZipFile(
        destination / f"{prefix}-Windows-x64.zip", "w", zipfile.ZIP_DEFLATED
    ) as out:
        for path in sorted(windows.rglob("*")):
            if path.is_file():
                out.write(path, path.relative_to(windows))
    checksums = []
    for path in sorted(destination.iterdir()):
        with path.open("rb") as handle:
            digest = hashlib.file_digest(handle, "sha256").hexdigest()
        checksums.append(f"{digest}  {path.name}\n")
    (destination / "SHA256SUMS.txt").write_text("".join(checksums), encoding="ascii")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--version", required=True)
    args = parser.parse_args()
    assemble(args.input, args.output, args.commit, args.version)


if __name__ == "__main__":
    main()
