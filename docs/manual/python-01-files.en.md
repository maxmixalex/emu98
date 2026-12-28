# 1. Introduction

[CASIO Python](python.en.md) » 1. Introduction　|　[previous](python.en.md)　|　[next](python-02-lexical.en.md)

This reference specifies the syntax and semantics of programs executed by CASIO Python. Chapters 2 through 10 cover tokens, objects, execution, expressions, statements and modules. The [library reference](python-11-builtins.en.md) describes built-in functions and modules.

## 1.1. Notation

A production defines the name on its left by a sequence on its right. Quoted strings denote literal tokens. A vertical bar separates alternatives. Parentheses group items and square brackets enclose optional items. A star permits zero or more repetitions and a plus requires at least one.

```text
identifier_list ::= identifier ("," identifier)*
```

For example, `x` and `x, y` match this rule. A trailing comma in `x,` does not. Productions do not describe name resolution or the types required by an operation.

## 1.2. File conventions

Choose CASIO Python under **Tools → Program editor**. A loaded ROM without PYTHON mode disables that choice.

| Item | Recommended for calculator editing |
| --- | --- |
| File name | Start with a letter. Use up to eight ASCII letters or digits, then `.py`. |
| Location | Keep the entry script and modules together in the storage root. |
| Text | Use the ASCII subset of UTF-8. Indent with spaces. |
| Calculator editor | The fx-9750GIII 3.40 editor accepts 150 lines of 127 characters each. |

These limits apply to on-device editing. Emu98 can open longer files. Execution also requires sufficient interpreter memory.

## 1.3. Interpreter profiles

The following results were obtained by running imports on OS 3.50 and 3.71 in Emu98. Each column describes both OS versions. A module bundled with an individual program is outside this table.

| Module | fx-9750GIII | fx-9860GIII | Graph 35+E II |
| --- | --- | --- | --- |
| `builtins`, `math`, `random`, `casioplot` | Yes | Yes | Yes |
| `turtle`, `from matplotlib import pyplot` | No | No | Yes |
| `typing`, `sys`, `os`, `time`, `io`, `json` | No | No | No |

**Implementation note.** On-device source editing, parsing, and execution impose separate limits. A long file may run even when it exceeds the editor's line limit. A successful parse does not resolve module names. Execution of an unavailable import raises `ImportError`.

**Implementation note.** The implementation described here is the MicroPython port on monochrome calculators. Version notes refer to calculator OS releases. A desktop Python version alone does not determine which constructs or modules are available.

[CASIO Python](python.en.md) » 1. Introduction　|　[previous](python.en.md)　|　[next](python-02-lexical.en.md)
