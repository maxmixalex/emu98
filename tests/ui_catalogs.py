"""Check that every frontend translation key and interpolation argument is present."""

import ast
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
TOPIC_FIELD = rf"((?:{STRING}\s*)+)"
TOPIC = re.compile(r"\{\s*" + r",\s*".join([TOPIC_FIELD] * 4) + r"\},")
PLACEHOLDER = re.compile(r"%\d+|%n")


class UiCatalogTests(unittest.TestCase):
    def test_coverage(self) -> None:
        sources = set()
        for source in (*QT_DIR.glob("*.cpp"), *QT_DIR.glob("*.hpp")):
            text = source.read_text(encoding="utf-8")
            patterns: tuple[re.Pattern[str], ...] = (CALL, BOUND, SINGLE)
            if source.name in {"debug_workspace.cpp", "scripts.cpp"}:
                patterns += (DEBUG_BUTTON,)
            if source.name == "program_editor.cpp":
                patterns += (re.compile(rf'\btool\(\s*"program-[^"]+",\s*({STRING})'),)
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
                self.assertFalse(sources.difference(catalog), sources.difference(catalog))
                for key, value in catalog.items():
                    self.assertIsInstance(value, str)
                    self.assertTrue(value.strip())
                    self.assertNotIn("\u00b7", key + value)
                    self.assertEqual(
                        sorted(PLACEHOLDER.findall(key)), sorted(PLACEHOLDER.findall(value))
                    )
                self.assertEqual(catalog["School Property"], "School Property")
                self.assertEqual(catalog["Mode Examen"], "Mode Examen")
                self.assertNotEqual(catalog["Monochrome LCD colors"], "Monochrome LCD colors")
                self.assertNotEqual(catalog["&File"], "&File")
                for key in (
                    "Manage Lua scripts",
                    "Manage Lua scripts…",
                    "Record keyboard macro as script",
                ):
                    self.assertNotEqual(catalog[key], key)

    def test_program_hints(self) -> None:
        # Descriptions are translated at lookup time to follow the current UI.
        source = (QT_DIR / "program_hints.hpp").read_text(encoding="utf-8")
        python, basic = source.split("Topic basic_topics[]", 1)
        descriptions = set()
        for table, expected in (
            (python, {"open", "draw_string", "math", "return", "nonlocal"}),
            (basic, {"Locate", "Prog", "IfEnd", "PxlTest", "Getkey"}),
        ):
            words: set[str] = set()
            for fields in TOPIC.findall(table):
                aliases, signature, description, example = (
                    "".join(json.loads(part) for part in re.findall(STRING, field))
                    for field in fields
                )
                self.assertTrue(signature and description and example)
                descriptions.add(description)
                for word in aliases.split():
                    self.assertNotIn(word, words)
                    words.add(word)
                    if table is python:
                        ast.parse(example.replace("@", word))
            self.assertLessEqual(expected, words)
        for language in sorted(LANGUAGES):
            path = QT_DIR / "i18n" / f"{language}.json"
            catalog = json.loads(path.read_text(encoding="utf-8"))
            with self.subTest(language=language):
                self.assertFalse(descriptions.difference(catalog), descriptions.difference(catalog))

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
