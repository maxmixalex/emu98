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
            for size in (16, 32, 64, 128):
                archive.writestr(f"emu98/frontend/qt/icons/emu98-{size}.png", b"\x89PNG\r\n\x1a\n")
        self.checkpoint = source
        self.windows = self.source / f"{PREFIX}-Windows-x64"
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
            "BUILD.txt",
        ):
            file = self.windows / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(BUILD_INFO if name == "BUILD.txt" else "fixture", encoding="ascii")
        self.notices = self.windows / "NOTICES.zip"
        with zipfile.ZipFile(self.notices, "w") as archive:
            for name in (
                "qtbase/LGPL-3.0-only.txt",
                "qtsvg/LGPL-3.0-only.txt",
                "qttools/LGPL-3.0-only.txt",
                "libusb/COPYING",
                "ty/LICENSE",
                "libusb/libusb-1.0.30.tar.bz2",
                "SOURCE.txt",
            ):
                archive.writestr("notices/" + name, "fixture")
        wheel = self.source / f"{PREFIX}-Python" / f"emu98_agent-{VERSION}-py3-none-any.whl"
        wheel.parent.mkdir(parents=True)
        with zipfile.ZipFile(wheel, "w") as archive:
            archive.writestr("emu98_agent/client.py", "fixture")
        for module in ("qtbase", "qtsvg", "qttools"):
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
                    "./cli-reference.md": b"documentation",
                    "./licenses/emuCasioCalc.txt": b"license",
                    "./licenses/casio-cg50.txt": b"license",
                    "./licenses/Cahute-CeCILL-2.1.txt": b"license",
                    "./emu98-cli": b"executable fixture",
                    "./BUILD.txt": BUILD_INFO.encode("ascii"),
                },
            )

    def test_assembly(self) -> None:
        assemble(self.source, self.output, COMMIT, VERSION)
        self.assertEqual(len(list(self.output.iterdir())), 9)
        checksums = (self.output / "SHA256SUMS.txt").read_text(encoding="ascii").splitlines()
        self.assertEqual(len(checksums), 8)
        for line in checksums:
            digest, name = line.split("  ", 1)
            self.assertEqual(digest, hashlib.sha256((self.output / name).read_bytes()).hexdigest())
        with zipfile.ZipFile(self.output / f"{PREFIX}-Windows-x64.zip") as archive:
            self.assertIsNone(archive.testzip())
            self.assertIn("runtime/platforms/qwindows.dll", archive.namelist())
            self.assertIn("resources/manual.qch", archive.namelist())
            self.assertIn("NOTICES.zip", archive.namelist())
            self.assertIn("resources/rom-dumper/E98DUMP.G1A", archive.namelist())
        self.assertTrue((self.output / f"emu98_agent-{VERSION}-py3-none-any.whl").is_file())
        with self.assertRaises(FileExistsError):
            assemble(self.source, self.output, COMMIT, VERSION)

    def test_wrong_commit(self) -> None:
        with self.assertRaisesRegex(ValueError, "Source archive commit mismatch"):
            assemble(self.source, self.output, "2" * 40, VERSION)
        self.assertFalse(self.output.exists())

    def test_build_info_only(self) -> None:
        (self.windows / "BUILD.txt").write_text(
            BUILD_INFO + "Target: Windows x64 MSVC 2022\n\nOpen emu98-qt.exe.\n", encoding="ascii"
        )
        with self.assertRaisesRegex(ValueError, "build metadata only"):
            assemble(self.source, self.output, COMMIT, VERSION)

    def test_wrong_version(self) -> None:
        (self.windows / "BUILD.txt").write_text(
            f"Commit: {COMMIT}\nVersion: 0.1.0\n", encoding="ascii"
        )
        with self.assertRaisesRegex(ValueError, "Artifact version"):
            assemble(self.source, self.output, COMMIT, VERSION)
        self.assertFalse(self.output.exists())

    def test_missing_license(self) -> None:
        with zipfile.ZipFile(self.notices, "w") as archive:
            archive.writestr("notices/SOURCE.txt", "fixture")
        with self.assertRaisesRegex(ValueError, "Missing notice"):
            assemble(self.source, self.output, COMMIT, VERSION)
        self.assertFalse(self.output.exists())

    def test_data_mirrors_the_personal_library(self) -> None:
        (self.windows / "data/manual.qch").touch()
        with self.assertRaisesRegex(ValueError, "Unexpected data directory entry"):
            assemble(self.source, self.output, COMMIT, VERSION)

    def test_unexpected_root_dll(self) -> None:
        (self.windows / "Qt6Gui.dll").touch()
        with self.assertRaisesRegex(ValueError, "Unexpected Windows package layout"):
            assemble(self.source, self.output, COMMIT, VERSION)

    def test_missing_commit_comment(self) -> None:
        with zipfile.ZipFile(self.checkpoint, "a") as archive:
            archive.comment = b""
        with self.assertRaisesRegex(ValueError, "Source archive commit mismatch"):
            assemble(self.source, self.output, COMMIT, VERSION)

    def test_missing_manual(self) -> None:
        (self.windows / "resources/manual.qch").unlink()
        with self.assertRaisesRegex(ValueError, "Missing Windows package file"):
            assemble(self.source, self.output, COMMIT, VERSION)
        self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
