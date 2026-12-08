"""Check that every frontend translation key and interpolation argument is present."""

import json
import re
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

QT_DIR = Path(__file__).resolve().parents[1] / "frontend" / "qt"
LANGUAGES = {"es", "de", "fr", "pt", "zh_CN", "ja"}
STRING = r'"(?:[^"\\]|\\.)*"'
CALL = re.compile(rf"\bui\(\s*((?:{STRING}\s*)+)\)")
PLACEHOLDER = re.compile(r"%\d+|%n")


class UiCatalogTests(unittest.TestCase):
    def test_coverage(self) -> None:
        sources = set()
        for source in QT_DIR.glob("*.cpp"):
            for match in CALL.findall(source.read_text(encoding="utf-8")):
                sources.add("".join(json.loads(part) for part in re.findall(STRING, match)))
        self.assertGreater(len(sources), 150)
        self.assertEqual({p.stem for p in (QT_DIR / "i18n").glob("*.json")}, LANGUAGES)
        for language in sorted(LANGUAGES):
            with self.subTest(language=language):
                catalog = json.loads(
                    (QT_DIR / "i18n" / f"{language}.json").read_text(encoding="utf-8")
                )
                self.assertLessEqual(sources, set(catalog))
                for key, value in catalog.items():
                    self.assertIsInstance(value, str)
                    self.assertTrue(value.strip())
                    self.assertEqual(
                        sorted(PLACEHOLDER.findall(key)), sorted(PLACEHOLDER.findall(value))
                    )
                self.assertNotEqual(catalog["LCD colors"], "LCD colors")
                self.assertNotEqual(catalog["&File"], "&File")

    def test_embedded_resources(self) -> None:
        root = ET.parse(QT_DIR / "i18n.qrc").getroot()
        group = root.find("qresource")
        self.assertIsNotNone(group)
        if group is None:
            self.fail("Missing resource group")
        self.assertEqual(group.get("prefix"), "/emu98/i18n")
        self.assertEqual(
            {node.get("alias") for node in group.findall("file")},
            {f"{x}.json" for x in LANGUAGES},
        )

    def test_no_manufacturer_mark(self) -> None:
        source = (QT_DIR / "faceplate.cpp").read_text(encoding="utf-8")
        self.assertNotIn('QStringLiteral("CASIO")', source)


if __name__ == "__main__":
    unittest.main()
