"""ROM-free verification of release assembly and commit/version rejection."""

import hashlib
import io
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path

from assemble_release import assemble

COMMIT = "1" * 40
VERSION = "0.3.0"
PREFIX = f"Emu98-{VERSION}"
BUILD_INFO = f"Commit: {COMMIT}\nVersion: {VERSION}\n"


def tar_fixture(path: Path, files: dict[str, bytes]) -> None:
    path.parent.mkdir(parents=True)
    with tarfile.open(path, "w:gz") as archive:
        for name, data in files.items():
            info = tarfile.TarInfo(name)
            info.size = len(data)
            info.mode = 0o755 if name == "./emu98-cli" else 0o644
            archive.addfile(info, io.BytesIO(data))


class ReleaseAssemblyTest(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        root = Path(self.temporary.name)
        self.source = root / "input"
        self.output = root / "output"
        source = self.source / "emu98-source-checkpoint" / "emu98-source.zip"
        source.parent.mkdir(parents=True)
        with zipfile.ZipFile(source, "w") as archive:
            archive.comment = COMMIT.encode("ascii")
            archive.writestr("emu98/README.md", "synthetic fixture")
        self.windows = self.source / f"{PREFIX}-Windows-x64"
        for name in (
            "emu98-qt.exe",
            "emu98-cli.exe",
            "platforms/qwindows.dll",
            "platforms/qoffscreen.dll",
            "Qt6Core.dll",
            "Qt6Gui.dll",
            "Qt6Widgets.dll",
            "Qt6Svg.dll",
            "LICENSE",
            "README.md",
            "pyproject.toml",
            "python/emu98_agent/client.py",
            "qt-licenses/LGPL-3.0-only.txt",
            "qt-licenses/qtsvg/LGPL-3.0-only.txt",
            "qt-licenses/SOURCE.txt",
            "BUILD.txt",
        ):
            file = self.windows / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(BUILD_INFO if name == "BUILD.txt" else "fixture", encoding="ascii")
        for module in ("qtbase", "qtsvg"):
            tar_fixture(
                self.source / f"{module}-source-6.8.3" / f"{module}-source-6.8.3.tar.gz",
                {
                    f"{module}/LICENSES/LGPL-3.0-only.txt": b"license",
                    f"{module}/CMakeLists.txt": b"source",
                },
            )
        for host, arch in (("Linux", "X64"), ("macOS", "ARM64")):
            name = f"{PREFIX}-CLI-{host}-{arch}"
            tar_fixture(
                self.source / name / f"{name}.tar.gz",
                {
                    "./LICENSE": b"license",
                    "./README.md": b"documentation",
                    "./pyproject.toml": b"package metadata",
                    "./python/emu98_agent/client.py": b"sdk",
                    "./emu98-cli": b"executable fixture",
                    "./BUILD.txt": BUILD_INFO.encode("ascii"),
                },
            )

    def test_assembly(self) -> None:
        assemble(self.source, self.output, COMMIT, VERSION)
        self.assertEqual(len(list(self.output.iterdir())), 7)
        checksums = (self.output / "SHA256SUMS.txt").read_text(encoding="ascii").splitlines()
        self.assertEqual(len(checksums), 6)
        for line in checksums:
            digest, name = line.split("  ", 1)
            self.assertEqual(digest, hashlib.sha256((self.output / name).read_bytes()).hexdigest())
        with zipfile.ZipFile(self.output / f"{PREFIX}-Windows-x64.zip") as archive:
            self.assertIsNone(archive.testzip())
            self.assertIn("platforms/qwindows.dll", archive.namelist())
        with self.assertRaises(FileExistsError):
            assemble(self.source, self.output, COMMIT, VERSION)

    def test_wrong_commit(self) -> None:
        with self.assertRaisesRegex(ValueError, "Source archive commit mismatch"):
            assemble(self.source, self.output, "2" * 40, VERSION)
        self.assertFalse(self.output.exists())

    def test_wrong_version(self) -> None:
        (self.windows / "BUILD.txt").write_text(
            f"Commit: {COMMIT}\nVersion: 0.1.0\n", encoding="ascii"
        )
        with self.assertRaisesRegex(ValueError, "Artifact version"):
            assemble(self.source, self.output, COMMIT, VERSION)
        self.assertFalse(self.output.exists())

    def test_missing_license(self) -> None:
        (self.windows / "qt-licenses/LGPL-3.0-only.txt").unlink()
        with self.assertRaisesRegex(ValueError, "Missing Windows package file"):
            assemble(self.source, self.output, COMMIT, VERSION)
        self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
