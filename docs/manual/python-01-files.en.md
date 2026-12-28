# 1. Source files and the execution environment

## File conventions

Choose CASIO Python under **Tools → Program editor**. A loaded ROM without PYTHON mode disables that choice.

| Item | Recommended for calculator editing |
| --- | --- |
| File name | Start with a letter. Use up to eight ASCII letters or digits, then `.py`. |
| Location | Keep the entry script and modules together in the storage root. |
| Text | Use the ASCII subset of UTF-8. Indent with spaces. |
| Calculator editor | The fx-9750GIII 3.40 editor accepts 150 lines of 127 characters each. |

These limits apply to on-device editing. Emu98 can open longer files. Execution also requires sufficient interpreter memory.

## Execution on import

The calculator imports the entry script as a module, executing its top-level statements in order. A def statement defines a function. Its body runs on a call. Put the entry call at module level. A call guarded by `__name__ == "__main__"` may never run.

```python
def main():
    print(6 * 7)

main()
```

A library module can contain just definitions to avoid starting interaction on import. See [modules and dependencies](python-10-modules.en.md).

## Interpreter profiles

The following results were obtained by running imports on OS 3.50 and 3.71 in Emu98. Each column describes both OS versions. A module bundled with an individual program is outside this table.

| Module | fx-9750GIII | fx-9860GIII | Graph 35+E II |
| --- | --- | --- | --- |
| `builtins`, `math`, `random`, `casioplot` | Yes | Yes | Yes |
| `turtle`, `from matplotlib import pyplot` | No | No | Yes |
| `typing`, `sys`, `os`, `time`, `io`, `json` | No | No | No |

**Implementation note.** On-device source editing, parsing, and execution impose separate limits. A long file may run even when it exceeds the editor's line limit. A successful parse does not resolve module names. Execution of an unavailable import raises `ImportError`.

[Table of contents](python.en.md)　[Lexical analysis ›](python-02-lexical.en.md)
