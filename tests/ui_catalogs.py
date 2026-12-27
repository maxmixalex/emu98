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
BOUND = re.compile(rf"\b(?:caption|hint|placeholder|action|submenu)\([^\n]*?,\s*({STRING})")
DEBUG_BUTTON = re.compile(rf"\b(?:button|field)\([^\n]*?,\s*({STRING})")
SINGLE = re.compile(rf"\b(?:menu|link|add_skin|step_button)\(\s*({STRING})")
PLACEHOLDER = re.compile(r"%\d+|%n")


class UiCatalogTests(unittest.TestCase):
    def test_coverage(self) -> None:
        sources = set()
        for source in (*QT_DIR.glob("*.cpp"), *QT_DIR.glob("*.hpp")):
            text = source.read_text(encoding="utf-8")
            patterns: tuple[re.Pattern[str], ...] = (CALL, BOUND, SINGLE)
            if source.name == "debug_workspace.cpp":
                patterns += (DEBUG_BUTTON,)
            for pattern in patterns:
                for match in pattern.findall(text):
                    sources.add("".join(json.loads(part) for part in re.findall(STRING, match)))
        sources.update({"Default", "Pink", "School Property", "White", "Mode Examen"})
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
                    self.assertNotIn("\u00b7", key + value)
                    self.assertEqual(
                        sorted(PLACEHOLDER.findall(key)), sorted(PLACEHOLDER.findall(value))
                    )
                self.assertEqual(catalog["School Property"], "School Property")
                self.assertEqual(catalog["Mode Examen"], "Mode Examen")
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
