# Files and entry points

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

A library module can contain just definitions to avoid starting interaction on import. See [modules and dependencies](python-08-modules.en.md).

[Contents](python.en.md)　[Lines and literals ›](python-02-lexical.en.md)
