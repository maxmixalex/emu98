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


def verify_cli(archive: Path, commit: str, version: str) -> None:
    with tarfile.open(archive, "r:gz") as tar:
        for name in ("LICENSE", "README.md", "pyproject.toml", "python/emu98_agent/client.py"):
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


def assemble(source: Path, destination: Path, commit: str, version: str) -> None:
    require(re.fullmatch(r"[0-9a-f]{40}", commit) is not None, "Invalid commit SHA")
    require(re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version) is not None, "Invalid version")
    prefix = f"Emu98-{version}"
    archive = source / "emu98-source-checkpoint" / "emu98-source.zip"
    with zipfile.ZipFile(archive) as zipped:
        require(zipped.comment == commit.encode("ascii"), "Source archive commit mismatch")
        require(zipped.testzip() is None, "Corrupt source archive")
    windows = source / f"{prefix}-Windows-x64"
    verify_build((windows / "BUILD.txt").read_text(encoding="utf-8-sig"), commit, version)
    for name in (
        "emu98-qt.exe",
        "emu98-cli.exe",
        "platforms/qwindows.dll",
        "platforms/qoffscreen.dll",
        "Qt6Core.dll",
        "Qt6Gui.dll",
        "Qt6Widgets.dll",
        "Qt6Svg.dll",
        "README.md",
        "python/emu98_agent/client.py",
        "LICENSE",
        "pyproject.toml",
        "qt-licenses/LGPL-3.0-only.txt",
        "qt-licenses/qtsvg/LGPL-3.0-only.txt",
        "qt-licenses/SOURCE.txt",
    ):
        require((windows / name).is_file(), f"Missing Windows package file: {name}")
    qt_sources = []
    for module in ("qtbase", "qtsvg"):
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
