"""Exercise the public LSP over standard input/output, without starting the workbench."""

import io
import json
import re
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from typing import Any
from urllib.parse import unquote

PYTHON = """# def phantom(x):
import math as m
def scale(
    value: float,
    factor: int = 2
) -> float:
    \"\"\"Scale a measurement.
    Returns the scaled value.\"\"\"
    return value * factor
numbers = [2, 4]
numbers.append(5)
result = scale(1.5, 3)
print("📐", m.sqrt(9))
count: int = "wrong"
bad = scale("bad", 2)
missing = scale()
"""
LUA = """-- function phantom()
-- function ignored()
local function strike(key)
    tap(key)
    hold({"OPTN", "EXP"}, duration.ms(250))
end
if calc.rom.series ~= "G" then
    strike("EXE")
end
local missing = (
"""
BASIC = """'4→Z
"5→Y"
1→A
Lbl 2
Locate 1,2,A
Goto 2
"""


def point(row: int, column: int) -> dict[str, int]:
    return {"line": row, "character": column}


def lsp_position(source: str, prefix: str) -> dict[str, int]:
    """Locate an insertion point using UTF-16 offsets, including non-BMP characters."""
    for row, line in enumerate(source.splitlines()):
        if line.startswith(prefix):
            return point(row, len(prefix.encode("utf-16-le")) // 2)
    raise AssertionError(prefix)


class Transcript:
    def __init__(self) -> None:
        self.data = bytearray()
        self.requests: set[str] = set()

    def send(self, name: str, method: str, **params: Any) -> None:
        rpc: dict[str, Any] = {"jsonrpc": "2.0", "method": method, "params": params}
        if name:
            assert name not in self.requests
            self.requests.add(name)
            rpc["id"] = name
        body = json.dumps(rpc, ensure_ascii=False).encode("utf-8")
        self.data.extend(f"Content-Length: {len(body)}\r\n\r\n".encode("ascii"))
        self.data.extend(body)

    def run(self, exe: str) -> dict[str, Any]:
        completed = subprocess.run(
            [exe, "--lsp"], input=bytes(self.data), stdout=subprocess.PIPE, timeout=30, check=True
        )
        stream = io.BytesIO(completed.stdout)
        results: dict[str, Any] = {}
        while header := stream.readline():
            assert header.startswith(b"Content-Length: "), header
            length = int(header.split(b":")[1])
            assert stream.readline() == b"\r\n"
            reply = json.loads(stream.read(length))
            assert reply["jsonrpc"] == "2.0" and reply["id"] not in results, reply
            results[reply["id"]] = reply["result"] if "result" in reply else reply["error"]
        assert results.keys() == self.requests, results.keys() ^ self.requests
        return results


def exchange(exe: str) -> dict[str, Any]:
    t = Transcript()
    t.send("before", "textDocument/documentSymbol")
    t.send("init", "initialize", processId=None, capabilities={})
    t.send("", "initialized")
    sources = {"casio-python": PYTHON, "lua": LUA, "casio-basic": BASIC}
    for language, source in sources.items():
        doc = {"uri": "untitled:" + language}
        t.send(
            "",
            "textDocument/didOpen",
            textDocument={
                **doc,
                "languageId": language,
                "version": 1,
                "text": source.replace("\n", "\r\n"),
            },
        )
        for feature in ("documentSymbol", "diagnostic"):
            t.send(language + feature, "textDocument/" + feature, textDocument=doc)

    def request(name: str, language: str, feature: str, prefix: str) -> None:
        t.send(
            name,
            "textDocument/" + feature,
            textDocument={"uri": "untitled:" + language},
            position=lsp_position(sources[language], prefix),
        )

    request("alias", "casio-python", "completion", 'print("📐", m.sq')
    request("member", "casio-python", "completion", "numbers.ap")
    request("sqrt", "casio-python", "hover", 'print("📐", m.sq')
    request("scale", "casio-python", "hover", "result = sc")
    request("return", "casio-python", "hover", "res")
    request("scale-def", "casio-python", "definition", "result = sc")
    request("param-def", "casio-python", "definition", "    return value * fac")
    request("py-signature", "casio-python", "signatureHelp", "result = scale(1.5, ")
    request("lua-tokens", "lua", "semanticTokens/full", "")
    request("query", "lua", "completion", "if calc.")
    request("arch", "lua", "hover", "if calc.rom.ser")
    request("strike", "lua", "hover", "    str")
    request("lua-def", "lua", "definition", "    str")
    request("lua-signature", "lua", "signatureHelp", '    hold({"OPTN", "EXP"}, ')
    request("locate", "casio-basic", "completion", "Loc")
    request("locate-tip", "casio-basic", "hover", "Loc")
    request("basic-def", "casio-basic", "definition", "Locate 1,2,A")
    request("label", "casio-basic", "definition", "Goto 2")
    request("basic-signature", "casio-basic", "signatureHelp", "Locate 1,2,")

    # Full synchronization. A duplicate or out-of-order revision cannot replace the latest text.
    doc = {"uri": "untitled:casio-python"}
    for version, text in ((3, "fixed = 42"), (2, "stale = 9"), (3, "duplicate = 8")):
        t.send(
            "",
            "textDocument/didChange",
            textDocument={**doc, "version": version},
            contentChanges=[{"text": text}],
        )
    t.send("changed", "textDocument/documentSymbol", textDocument=doc)
    t.send("clean", "textDocument/diagnostic", textDocument=doc)
    t.send("", "textDocument/didClose", textDocument=doc)
    t.send("closed", "textDocument/documentSymbol", textDocument=doc)
    t.send("shutdown", "shutdown")
    t.send("", "exit")
    return t.run(exe)


def check(replies: dict[str, Any]) -> None:
    def labels(name: str) -> set[str]:
        return {item["label"].strip() for item in replies[name]}

    def hover(name: str) -> str:
        return "\n".join(
            item if isinstance(item, str) else item["value"] for item in replies[name]["contents"]
        )

    def diagnostics(language: str) -> set[int]:
        result = replies[language + "diagnostic"]
        assert result["kind"] == "full"
        return {item["range"]["start"]["line"] for item in result["items"]}

    assert replies["before"]["code"] == -32002
    assert replies["init"]["capabilities"]["textDocumentSync"] == 1
    assert replies["closed"]["code"] == -32602
    assert replies["shutdown"] is None

    assert {i["name"] for i in replies["casio-pythondocumentSymbol"]} >= {
        "scale",
        "value",
        "factor",
        "numbers",
        "result",
    }
    for language in ("casio-python", "lua", "casio-basic"):
        symbols = {i["name"].lower() for i in replies[language + "documentSymbol"]}
        assert not symbols.intersection({"phantom", "ignored", "z", "y"}), symbols
    assert "sqrt" in labels("alias") and "append" in labels("member")
    assert "math.sqrt" in hover("sqrt") and "float" in hover("sqrt")
    assert "factor: int = 2" in hover("scale") and "Returns the scaled value." in hover("scale")
    assert "float" in hover("return")
    assert replies["scale-def"]["range"]["start"] == point(2, 4)
    assert replies["param-def"]["range"]["start"] == point(4, 4)
    assert diagnostics("casio-python") == {13, 14, 15}, replies["casio-pythondiagnostic"]

    assert set(replies["lua-tokens"]["data"][3::5]) >= {1, 3, 6, 8}
    assert {"isOn", "model", "rom", "cpu", "screen", "memory", "keyboard"} <= labels("query")
    assert "series" in hover("arch")
    assert "strike" in hover("strike")
    assert replies["lua-def"]["range"]["start"] == point(2, 15)
    assert 9 in diagnostics("lua"), replies["luadiagnostic"]

    assert "Locate" in labels("locate") and "Locate x,y,value" in hover("locate-tip")
    assert replies["basic-def"]["range"]["start"] == point(2, 2)
    assert replies["label"]["range"]["start"] == point(3, 4)
    assert not diagnostics("casio-basic")
    for key, index in (("py", 1), ("lua", 1), ("basic", 2)):
        signature = replies[key + "-signature"]
        assert signature["activeParameter"] == index
        assert len(signature["signatures"][0]["parameters"]) == index + 1

    assert [item["name"] for item in replies["changed"]] == ["fixed"]
    assert replies["clean"]["items"] == []


def check_imports(exe: str) -> None:
    """A first request must work without a background index of the host's site-packages."""
    with TemporaryDirectory() as folder:
        doc = {"uri": (Path(folder).resolve() / "main.pyi").as_uri()}
        script = '''"""An example
module."""
from __future__ import annotations
def choose(value: Lit): pass
sq
ran
draw_s
forw
scatt
'''
        t = Transcript()
        t.send("init", "initialize")
        t.send(
            "",
            "textDocument/didOpen",
            textDocument={**doc, "text": script, "languageId": "casio-python", "version": 1},
        )
        cases = [
            ("def choose(value: Lit", "typing", "Literal"),
            ("sq", "math", "sqrt"),
            ("ran", "random", "randint"),
            ("draw_s", "casioplot", "draw_string"),
            ("forw", "turtle", "forward"),
            ("scatt", "matplotlib.pyplot", "scatter"),
        ]
        for prefix, _, name in cases:
            t.send(
                name,
                "textDocument/completion",
                textDocument=doc,
                position=lsp_position(script, prefix),
            )
        t.send("", "exit")
        actual = t.run(exe)
        assert actual["Literal"][0]["label"] == "Literal", actual["Literal"]
        for _, module, name in cases:
            matches = [item for item in actual[name] if item["label"] == name]
            assert len(matches) == 1, actual[name]
            assert module in matches[0]["detail"]
            assert matches[0]["additionalTextEdits"] == [
                {
                    "newText": f"from {module} import {name}\n",
                    "range": {"start": point(3, 0), "end": point(3, 0)},
                }
            ]


def check_calculator_imports(exe: str) -> None:
    with TemporaryDirectory() as folder:
        root = Path(folder).resolve()
        (root / "vectors.py").write_text("def norm(x): return abs(x)\n", encoding="utf-8")
        (root / "pydantic.pyi").write_text("class BaseModel: ...\n", encoding="utf-8")
        doc = {"uri": (root / "main.py").as_uri()}
        t = Transcript()
        t.send("init", "initialize")
        lines = [
            "from ",
            "from py",
            "import math as m, vec",
            "from pydantic import B",
            "from vectors import no",
            "from matplotlib import ",
            "import ty",
            "from math import sq",
            "from math i",
            "def choose(value: Lit",
            "import math as m, py",
            "from pydantic import (\n Base",
            "from math import (\n sq",
            "print('#', sqr",
            "x = '#'  # sqr",
            'print("a#b", "sqr',
            's = """#\n#"""\nprint(s, sqr',
            's = """#\nsqr',
        ]
        for i, line in enumerate(lines):
            if not i:
                t.send(
                    "",
                    "textDocument/didOpen",
                    textDocument={**doc, "text": line, "languageId": "casio-python", "version": 1},
                )
            else:
                t.send(
                    "",
                    "textDocument/didChange",
                    textDocument={**doc, "version": i + 1},
                    contentChanges=[{"text": line}],
                )
            t.send(
                str(i),
                "textDocument/completion",
                textDocument=doc,
                position=point(line.count("\n"), len(line.split("\n")[-1])),
            )
        t.send("", "exit")
        result = t.run(exe)
        labels = [{x["label"] for x in result[str(i)]} for i in range(len(lines))]
        assert labels[0] == {
            "math",
            "random",
            "builtins",
            "matplotlib",
            "turtle",
            "casioplot",
            "vectors",
        }, labels[0]
        assert not labels[1] and not labels[3] and not labels[6], labels
        assert labels[2] == {"vectors"} and labels[4] == {"norm"}, labels
        assert labels[5] == {"pyplot"} and "sqrt" in labels[7], labels
        assert labels[8] == {"import"} and "Literal" not in labels[9], labels
        assert not labels[10] and not labels[11] and "sqrt" in labels[12], labels
        assert "sqrt" in labels[13] and "sqrt" in labels[16], labels
        assert all("sqrt" not in labels[i] for i in (14, 15, 17)), labels


def check_graph_imports(exe: str) -> None:
    for graph in (False, True):
        t = Transcript()
        t.send("init", "initialize")
        script = "forw\nscatt\ndef demo(forward):\n    return forw\n"
        doc = {"uri": "untitled:casio-python"}
        t.send(
            "",
            "textDocument/didOpen",
            textDocument={
                **doc,
                "text": script,
                "languageId": "casio-python",
                "graphModules": graph,
                "version": 1,
            },
        )
        for prefix in ("forw", "scatt", "    return forw"):
            t.send(
                prefix,
                "textDocument/completion",
                textDocument=doc,
                position=lsp_position(script, prefix),
            )
        t.send("", "exit")
        actual = t.run(exe)
        for prefix, label in (("forw", "forward"), ("scatt", "scatter")):
            assert any(x["label"] == label for x in actual[prefix]) == graph, actual[prefix]
        local = [x for x in actual["    return forw"] if x["label"] == "forward"]
        assert len(local) == 1 and not local[0].get("additionalTextEdits"), local


def check_project(exe: str) -> None:
    """Use real files, an unsaved edit, a captured value and the case in which y is exact."""
    with TemporaryDirectory() as folder:
        root = Path(folder).resolve()
        module = root / "arith.py"
        module.write_text("def twice(n: int):\n    return 2 * n\n", encoding="utf-8")
        doc = {"uri": (root / "main.py").as_uri()}
        script = """from arith import twice
from casioplot import set_pixel
def add(x: int, y: int):
    return x+y
def make(n: int):
    def inner():
        return n
    return inner
value = twice(2)
set_pixel(1, 2, [0, 0, 0])
def open(label: str) -> str:
    "Get a label from the local project."
    return label
custom = open('x')
def sum_pair(x: int, y: int): return x+y
total = sum_pair(1, 2)
from typing import Literal
def pick(key: Literal['low','high'], count: Literal[1, 4]): return key * count
pick('low', 4)
"""
        t = Transcript()
        t.send("init", "initialize")
        t.send(
            "",
            "textDocument/didOpen",
            textDocument={**doc, "text": script, "languageId": "casio-python", "version": 1},
        )
        for name, method, prefix in (
            ("complete", "completion", "    return x+y"),
            ("hint", "hover", "value = tw"),
            ("add", "hover", "def ad"),
            ("same_line", "hover", "total = sum_p"),
            ("total", "hover", "tot"),
            ("signature", "signatureHelp", "total = sum_pair(1, "),
            ("matches", "completion", "total = sum_p"),
            ("literals", "completion", "pick('"),
            ("numbers", "completion", "pick('low', "),
            ("module", "definition", "value = tw"),
            ("capture", "definition", "        return n"),
            ("pixel", "hover", "set_pix"),
            ("shadow", "hover", "custom = ope"),
            ("closure", "hover", "        return n"),
            ("tokens", "semanticTokens/full", ""),
            ("inlays", "inlayHint", ""),
            ("diag", "diagnostic", ""),
        ):
            t.send(
                name,
                "textDocument/" + method,
                textDocument=doc,
                position=lsp_position(script, prefix),
            )
        t.send("", "exit")
        actual = t.run(exe)
        assert any(row["kind"] == 1 and "int" in str(row["label"]) for row in actual["inlays"]), (
            actual["inlays"]
        )
        assert actual["complete"][0]["label"] == "y"
        for key in ("add", "same_line"):
            assert actual[key]["contents"][0]["value"].endswith("-> int"), actual[key]
        assert "int" in actual["total"]["contents"][0]["value"]
        assert actual["signature"]["signatures"][0]["label"].endswith("-> int"), actual["signature"]
        assert "-> int" in actual["matches"][0]["detail"], actual["matches"][0]
        assert {x["label"] for x in actual["literals"]} == {"low", "high"}, actual["literals"][:3]
        assert [x["label"] for x in actual["numbers"][:2]] == ["1", "4"], actual["numbers"][:3]
        assert unquote(actual["module"]["uri"]).lower() == unquote(module.as_uri()).lower(), actual[
            "module"
        ]
        assert actual["capture"]["range"]["start"] == point(4, 9)
        assert "int" in actual["closure"]["contents"][0]["value"]
        assert "twice(n: int) -> int" in actual["hint"]["contents"][0]["value"]
        assert "set_pixel" in actual["pixel"]["contents"][0]["value"]
        shadow = actual["shadow"]["contents"]
        assert "open(label: str)" in shadow[0]["value"]
        assert shadow[1:] == ["Get a label from the local project."]
        assert {0, 1, 2}.issubset(set(actual["tokens"]["data"][3::5]))
        assert [i["code"] for i in actual["diag"]["items"]] == ["unavailable-api"], actual["diag"]
        assert "typing" in actual["diag"]["items"][0]["message"]


def check_calculator_apis(exe: str) -> None:
    script = """import math as m
import random
import turtle as t
from matplotlib import pyplot as plt
import casioplot as c
def set_pixel(x: int): return x
x = m.isqrt(9)
y = random.choice([1,2])
t.forward(10)
plt.scatter([1], [2])
c.set_pixel(1, 2)
spx
"""
    t = Transcript()
    t.send("init", "initialize")
    doc = {"uri": "untitled:casio-python"}
    t.send(
        "",
        "textDocument/didOpen",
        textDocument={**doc, "text": script, "languageId": "casio-python", "version": 1},
    )
    for name, line in (
        ("math", "x = m."),
        ("random", "y = random."),
        ("turtle", "t.fo"),
        ("plot", "plt.sca"),
        ("fuzzy", "spx"),
    ):
        t.send(
            name, "textDocument/completion", textDocument=doc, position=lsp_position(script, line)
        )
    for name, prefix in (("forward", "t.forw"), ("scatter", "plt.scat")):
        t.send(name, "textDocument/hover", textDocument=doc, position=lsp_position(script, prefix))
    t.send("issues", "textDocument/diagnostic", textDocument=doc)
    results = t.run(exe)
    assert "pen is down" in results["forward"]["contents"][1], results["forward"]
    assert "xlist and ylist" in results["scatter"]["contents"][1], results["scatter"]
    labels = {
        key: {item["label"] for item in results[key]}
        for key in ("math", "random", "turtle", "plot")
    }
    assert "sqrt" in labels["math"] and "isqrt" not in labels["math"]
    assert "choice" in labels["random"] and "choices" not in labels["random"]
    assert "forward" in labels["turtle"] and "scatter" in labels["plot"]
    assert results["fuzzy"][0]["label"] == "set_pixel"
    assert any(
        issue["code"] == "unavailable-api" and "math.isqrt" in issue["message"]
        for issue in results["issues"]["items"]
    ), results["issues"]


def check_builtin_members(exe: str) -> None:
    """Check calculator members without hiding methods on user types."""
    script = """text = "abc"
data = b"abc"
n = 42
span = range(4)
z = 2 + 3j
text.encode()
data.decode()
n.bit_length()
span.count(3)
text.format()
text.startswith("a")
n.to_bytes(1, "big")
span.start
z.real
print("text.encode()")
# text.encode()
class Codec:
    def encode(self): return 1
codec = Codec()
codec.encode()
def convert(str: Codec):
    return str.encode()
"""
    t = Transcript()
    t.send("init", "initialize")
    doc = {"uri": "untitled:casio-python"}
    t.send(
        "",
        "textDocument/didOpen",
        textDocument={**doc, "text": script, "languageId": "casio-python", "version": 1},
    )
    t.send("issues", "textDocument/diagnostic", textDocument=doc)
    for prefix in ("text.en", "data.", "n.", "span.", "z.", "codec.en", "    return str.en"):
        t.send(
            prefix,
            "textDocument/completion",
            textDocument=doc,
            position=lsp_position(script, prefix),
        )
    results = t.run(exe)
    diagnostics = results.pop("issues")["items"]
    assert {
        issue["range"]["start"]["line"]
        for issue in diagnostics
        if issue["code"] == "unavailable-api"
    } == {5, 6, 7, 8}, diagnostics
    names = {
        key: {item["label"] for item in value} for key, value in results.items() if key != "init"
    }
    assert "endswith" in names["text.en"] and "encode" not in names["text.en"]
    assert "lower" in names["data."] and "decode" not in names["data."]
    assert "to_bytes" in names["n."] and "bit_length" not in names["n."]
    assert "start" in names["span."] and "count" not in names["span."]
    assert "real" in names["z."] and "conjugate" not in names["z."]
    assert "encode" in names["codec.en"] and "encode" in names["    return str.en"]
    # Incomplete method names on chained calls must work while typing, even
    # when ty has no declaration for the incomplete expression.
    t = Transcript()
    t.send("init", "initialize")
    for version, line in enumerate(
        (
            '"abc".strip().en',
            "(5).bi",
            "range(5).co",
            "class range:\n    def count(self): return 1\nrange().co",
        ),
        1,
    ):
        if version == 1:
            t.send(
                "",
                "textDocument/didOpen",
                textDocument={
                    **doc,
                    "text": line,
                    "languageId": "casio-python",
                    "version": version,
                },
            )
        else:
            t.send(
                "",
                "textDocument/didChange",
                textDocument={**doc, "version": version},
                contentChanges=[{"text": line}],
            )
        t.send(
            str(version),
            "textDocument/completion",
            textDocument=doc,
            position=lsp_position(line, line.splitlines()[-1]),
        )
    replies = t.run(exe)
    assert {i["label"] for i in replies["1"]} == {"endswith"}, replies["1"]
    assert not replies["2"] and not replies["3"]
    assert "count" in {i["label"] for i in replies["4"]}


def check_builtin_context(exe: str) -> None:
    """Calculator signatures follow bindings, even with a user function of the same name."""
    doc = {"uri": "untitled:casio-python"}
    t = Transcript()
    t.send("init", "initialize")
    script = """# enumerate is unavailable
my_enumerate = 'enumerate'
enu
import builtins as b
b.enumerate([2])
pow(2, 3)
next([1])
open("file")
print(1)
def use(print, enumerate):
    print(enumerate)
    return enu
def outer():
    def pow(x: int): return x
    return pow(1)
def custom():
    def enumerate(x: int): return x
    return enu
"""
    script += 'import math\nmath.pow(2,3)\nopen("x", "w")\n'
    # A file containing many ordinary tokens must not lose later compatibility warnings.
    script += "# text.encode()\n" * 140 + 'text = "abc"\ntext.encode()\n'
    t.send(
        "",
        "textDocument/didOpen",
        textDocument={**doc, "text": script, "languageId": "casio-python", "version": 1},
    )
    for name, method, prefix in (
        ("modes", "completion", 'open("x", "'),
        ("keywords", "completion", 'open("x", '),
        ("module_pow", "hover", "math.po"),
        ("comment", "completion", "enu"),
        ("member", "completion", "b.enu"),
        ("parameter", "completion", "    return enu"),
        ("local", "signatureHelp", "    return pow("),
        ("shadow", "hover", "    return po"),
        ("tokens", "semanticTokens/full", ""),
        ("diag", "diagnostic", ""),
    ):
        t.send(
            name, "textDocument/" + method, textDocument=doc, position=lsp_position(script, prefix)
        )
    native = {"pow": "(x, y)", "next": "(iterator)", "open": "(name)"}
    for name in native:
        for method in ("hover", "completion", "signatureHelp"):
            prefix = name + "(" if method == "signatureHelp" else name[:2]
            t.send(
                name + method,
                "textDocument/" + method,
                textDocument=doc,
                position=lsp_position(script, prefix),
            )
    t.send("custom", "textDocument/completion", textDocument=doc, position=point(17, 14))
    t.send(
        "",
        "textDocument/didChange",
        textDocument={**doc, "version": 2},
        contentChanges=[{"text": "from builtins import enu"}],
    )
    t.send("explicit", "textDocument/completion", textDocument=doc, position=point(0, 24))
    actual = t.run(exe)
    assert not any(item.get("kind") == 12 for item in actual["modes"]), actual["modes"]
    assert not any(item["label"].endswith("=") for item in actual["keywords"])
    assert "NotImplementedError" not in str(actual["module_pow"]), actual["module_pow"]
    for context in ("comment", "member", "explicit", "parameter", "custom"):
        labels = {item["label"] for item in actual[context]}
        assert ("enumerate" in labels) == (context in {"parameter", "custom"}), (context, labels)
    for name, arguments in native.items():
        h = actual[name + "hover"]["contents"][0]["value"]
        assert h == name + arguments, h
        completion = next(item for item in actual[name + "completion"] if item["label"] == name)
        assert completion["detail"] == "def " + name + arguments, completion
        signatures = actual[name + "signatureHelp"]["signatures"]
        assert len(signatures) == 1 and signatures[0]["label"] == arguments, signatures
    assert "(x: int)" in actual["local"]["signatures"][0]["label"], actual["local"]
    assert "pow(x: int)" in actual["shadow"]["contents"][0]["value"], actual["shadow"]
    errors = actual["diag"]["items"]
    assert {e["range"]["start"]["line"] for e in errors if e.get("code") == "unavailable-api"} == {
        4,
        len(script.splitlines()) - 1,
    }, errors
    data = actual["tokens"]["data"]
    tokens = {}
    row = col = 0
    for i in range(0, len(data), 5):
        delta, step, _length, kind, flags = data[i : i + 5]
        row += delta
        col = step if delta else col + step
        tokens[row, col] = (kind, flags)
    assert tokens[8, 0] == (1, 1), tokens
    assert tokens[10, 4][1] == 0 and tokens[14, 11] == (1, 0), tokens


def check_editor_bindings(exe: str) -> None:
    t = Transcript()
    t.send("init", "initialize")
    source = """a = 0
while a < 100:
    a += 1
print(a)
decimal = -0.25
mask = 0xFE
words = "Hello"
annotated: int = 0
expression = 1 / 2
text = \"\"\"
fake = 4
\"\"\"
"""
    script = """press "SHIFT"
run(1000)
release "SHIFT"
assert(calc.cpu.pc == 0xA0000000)
assert(calc.memory.read16(0x88000000) == 0x1234)
tap "UP"
local before = emu.cycles
run(1000)
assert(emu.cycles == before + 1000)
"""
    py = {"uri": "untitled:python-loop"}
    lua = {"uri": "untitled:script"}
    for doc, language, text in ((py, "casio-python", source), (lua, "lua", script)):
        t.send(
            "",
            "textDocument/didOpen",
            textDocument={**doc, "version": 1, "languageId": language, "text": text},
        )
    t.send("hover", "textDocument/hover", textDocument=py, position=point(0, 0))
    t.send("inlays", "textDocument/inlayHint", textDocument=py)
    t.send("diagnostics", "textDocument/diagnostic", textDocument=lua)
    t.send("registers", "textDocument/completion", textDocument=lua, position=point(3, 16))
    t.send("cycles", "textDocument/signatureHelp", textDocument=lua, position=point(1, 4))
    t.send("address", "textDocument/hover", textDocument=lua, position=point(4, 21))
    t.send("", "exit")
    actual = t.run(exe)
    assert actual["hover"]["contents"][0]["value"] == "a : int", actual["hover"]
    labels = {
        hint["position"]["line"]: hint["label"]
        for hint in actual["inlays"]
        if hint["kind"] == 1 and isinstance(hint["label"], str)
    }
    assert {0: ": int", 4: ": float", 5: ": int", 6: ": str"}.items() <= labels.items(), labels
    assert not {7, 8, 10}.intersection(labels), labels
    assert not actual["diagnostics"]["items"], actual["diagnostics"]
    assert {"pc", "r15", "mach"} <= {item["label"] for item in actual["registers"]}
    assert "cycles" in actual["cycles"]["signatures"][0]["label"]
    assert "read16" in str(actual["address"])


def check_lua_api(exe: str) -> None:
    """Check the actual EmmyLua index, including operators and translated field prose."""
    root = Path(__file__).resolve().parents[1]
    api = root / "frontend" / "qt"
    catalog = json.loads((api / "lua_api.json").read_text(encoding="utf-8"))
    annotations = (api / "emu98.lua").read_text(encoding="utf-8")
    comments = set(
        re.findall(r"^---(?:@field [^ ]+ [^ ]+ )?([^@\n].+)$", annotations, re.MULTILINE)
    )
    assert comments == set(catalog), comments ^ set(catalog)
    languages = ["en", "zh-CN", "de", "fr", "es-MX", "ja", "pt-BR"]
    assert all(
        set(entry) == {locale[:2] for locale in languages[1:]} and all(entry.values())
        for entry in catalog.values()
    )
    source = """local ms, s = duration.ms, duration.s
local delay = s(1) + ms(250)
local scaled = delay * 2
local half = delay / 2
local reversed = 2 * delay
local rest = delay - ms(1)
if calc.rom.series == "G" then
    tap "SHIFT"
end
wait(scaled)
wait(half)
wait(reversed)
hold({"OPTN", "EXP"}, rest)
local frame = calc.screen.capture()
print(frame.pixel(1, 2), frame.hash(), frame.format, frame.data, frame.stride)
print(calc.cpu.registers(), calc.cpu.register("pc"), calc.cpu.architecture)
print(calc.keyboard.keys(), calc.keyboard.hasKey("F1"), calc.keyboard.tapCycles("EXE"))
print(calc.memory.byteOrder, calc.memory.read(0x88001000, 10))
print(delay.nanoseconds, delay < rest, delay <= rest, delay == rest)
if confirm("Continue?") then message(calc.model) end
"""
    for locale in languages:
        t = Transcript()
        t.send("init", "initialize", locale=locale)
        doc = {"uri": "untitled:script"}
        t.send(
            "",
            "textDocument/didOpen",
            textDocument={**doc, "version": 1, "languageId": "lua", "text": source},
        )
        t.send("valid", "textDocument/diagnostic", textDocument=doc)
        for name, prefix in [
            ("series", "if calc.rom.ser"),
            ("unit", "local ms, s = duration.m"),
            ("sum", "local del"),
            ("product", "local sca"),
            ("quotient", "local hal"),
            ("reverse", "local rev"),
            ("difference", "local res"),
        ]:
            t.send(
                name, "textDocument/hover", textDocument=doc, position=lsp_position(source, prefix)
            )
        if locale == "en":
            invalid = """wait(1)
wait("1ms")
hold("SHIFT", 1)
wait(duration.ms("1"))
calc.cpu.r0 = 0
"""
            t.send(
                "",
                "textDocument/didChange",
                textDocument={**doc, "version": 2},
                contentChanges=[{"text": invalid}],
            )
            t.send("invalid", "textDocument/diagnostic", textDocument=doc)
            for path in sorted((root / "data" / "script").glob("*.lua")):
                script = {"uri": path.as_uri()}
                t.send(
                    "",
                    "textDocument/didOpen",
                    textDocument={
                        **script,
                        "version": 1,
                        "languageId": "lua",
                        "text": path.read_text(encoding="utf-8"),
                    },
                )
                t.send(path.name, "textDocument/diagnostic", textDocument=script)
                t.send("", "textDocument/didClose", textDocument=script)
        t.send("", "exit")
        result = t.run(exe)
        assert not result["valid"]["items"], (locale, result["valid"])
        for name in ("sum", "product", "quotient", "reverse", "difference"):
            assert ": Duration" in str(result[name]), (locale, name, result[name])
        for name, key in [
            ("unit", "Create a duration from milliseconds."),
            ("series", "Hardware family."),
        ]:
            expected = catalog[key].get(locale[:2], key)
            assert expected in str(result[name]), (locale, name, result[name])
        assert all(f'"{series}"' in str(result["series"]) for series in ("G", "GII", "GIII"))
        if locale == "en":
            issues = {item["range"]["start"]["line"] for item in result["invalid"]["items"]}
            assert issues == set(range(5)), result["invalid"]
            for key, item in result.items():
                if key.endswith(".lua"):
                    assert not item["items"], (key, item)


def check_manual(exe: str) -> None:
    """Validate the published code blocks using the same parsers as the editor."""
    t = Transcript()
    t.send("init", "initialize")
    folder = Path(__file__).resolve().parents[1] / "docs" / "manual"
    for path in sorted(folder.glob("basic*.md")):
        for index, text in enumerate(
            re.findall(
                r"^```basic\n(.*?)\n```",
                path.read_text(encoding="utf-8"),
                re.MULTILINE | re.DOTALL,
            )
        ):
            name = f"{path.name}-{index}"
            doc = {"uri": (folder / name).as_uri()}
            t.send(
                "",
                "textDocument/didOpen",
                textDocument={**doc, "text": text, "languageId": "casio-basic", "version": 1},
            )
            t.send(name, "textDocument/diagnostic", textDocument=doc)
            t.send("", "textDocument/didClose", textDocument=doc)
    t.send("", "exit")
    output = t.run(exe)
    del output["init"]
    assert output
    errors = {key: value["items"] for key, value in output.items() if value["items"]}
    assert not errors, errors


if __name__ == "__main__":
    check(exchange(sys.argv[1]))
    check_imports(sys.argv[1])
    check_calculator_imports(sys.argv[1])
    check_graph_imports(sys.argv[1])
    check_project(sys.argv[1])
    check_calculator_apis(sys.argv[1])
    check_builtin_members(sys.argv[1])
    check_builtin_context(sys.argv[1])
    check_editor_bindings(sys.argv[1])
    check_lua_api(sys.argv[1])
    check_manual(sys.argv[1])
