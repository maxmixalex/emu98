# Exchanging files and deploying projects

<a id="section-1"></a>

## File format

PYTHON mode stores plain `.py` text in storage memory. Select storage memory when importing through Emu98. Use distinct file names to retain multiple versions. A CASIO BASIC G1M container cannot serve as Python source.

| Property | Behavior in the calculator editor |
| --- | --- |
| Characters | Use printable ASCII. Keep UTF-8 files within ASCII and omit the byte order mark. |
| Line breaks | Reads LF, CR and CRLF. Saves edited files with CRLF. |
| Indentation | Opening a file replaces each tab with two spaces. |
| File size | The 3.50 calculator editor accepts 150 lines of 127 characters each. |

**Note** `Invalid Data Size` means the editor cannot load the file. RUN in the file list may still execute it. Conversely, a file the editor can open may exhaust memory at runtime.

Normalize indentation before copying a file between editors. A tab that aligns under a four-space indent on the computer becomes two spaces on opening. If one line uses a tab and the next uses four spaces, lines that looked like siblings can end up at different depths. Convert the entire block to spaces. Leave spaces within quoted text intact.

A long expression can span physical lines inside parentheses. Each line counts toward the editor's line limit. Keep the closing delimiter in the file, even when the final operand ends at the right edge of the screen.

```python
base = 980
offset = 15
scale = 0.001
period = ((base + offset)
          * scale)
print(period)
```

<a id="section-2"></a>

## Placing modules

From the file list, the shell looks in the displayed directory for modules. From the calculator editor it uses the current file’s directory. Put the entry script beside its imported `.py` files. Emu98 project transfer targets the root of storage memory.

A project with `main.py`, `units.py` and `units.pyi` needs only the two `.py` files in storage. In `main.py` write `import units`. A file named `units.py.txt` has the wrong extension, even if the computer hides the final suffix. Two versions named `UNITS.py` and `units.py` refer to the same calculator file. Give them different base names if both are needed.

Suppose `main.py` imports `draw` and `series` and `draw.py` also imports `series`. The program needs three source files in total. Two references to `series.py` still require just one copy. An accompanying `series.pyi` declaration stays on the computer. Copying just `main.py` into another directory can leave the other two files unavailable when launching there.

<a id="section-3"></a>

## Sending a project from the computer

Save each module and open the entry file in the program editor. F5 sends the entry file and statically discoverable dependencies and starts debugging. Check collisions, especially files edited separately on the calculator. See [dependency discovery](python-10-modules.en.md#section-4).

Double-click a script in storage management to edit its calculator copy. Use Save As to keep a local copy. If the files have diverged, save them separately and compare before replacing either one.

The same name can occur in the entry directory, in storage memory and in the current shell namespace. Replacing just `units.py` can leave the existing `units` module and a function obtained with `from units import convert` derived from the old source. Leaving the shell and running the entry again recreates the bindings using the files in storage memory.

**Project preview**　After pressing F5, choose a source file if several local files match one module. In the preview, review the source, size and action for the entry point and each dependency.

| Status | Action on confirmation |
| --- | --- |
| New | Create a file on the calculator. |
| Replace | Write the chosen version over the existing file. |
| Unchanged | Reuse the identical file on the calculator. |

The editor sends a single new file directly. Cancel the preview to leave every file in the batch unwritten.
