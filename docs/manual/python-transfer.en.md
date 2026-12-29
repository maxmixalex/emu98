# Exchanging files and deploying projects

[CASIO Python](python.en.md) » [Using the calculator and Emu98](python-using.en.md) » Exchanging files and deploying projects  |  [Previous](python-shell.en.md)  |  [Next](python-17-editor.en.md)

## File format

PYTHON mode stores plain `.py` text in storage memory. Select storage memory when importing through Emu98. Use distinct file names to retain multiple versions. A CASIO BASIC G1M container cannot serve as Python source.

| Property | Behavior in the calculator editor |
| --- | --- |
| Characters | Use printable ASCII. Keep UTF-8 files within ASCII and omit the byte order mark. |
| Line breaks | Reads LF, CR and CRLF. Saves edited files with CRLF. |
| Indentation | Opening a file replaces each tab with two spaces. |
| File size | The 3.50 calculator editor accepts 150 lines of 127 characters each. |

**Note** `Invalid Data Size` means the editor cannot load the file. RUN in the file list may still execute it. Conversely, a file the editor can open may exhaust memory at runtime.

## Placing modules

From the file list, the shell looks in the displayed directory for modules. From the calculator editor it uses the current file’s directory. Put the entry script beside its imported `.py` files. Emu98 project transfer targets the root of storage memory.

## Sending a project from the computer

Save each module and open the entry file in the program editor. F5 sends the entry file and statically discoverable dependencies and starts debugging. Check collisions, especially files edited separately on the calculator. See [dependency discovery](python-10-modules.en.md#section-4).

Double-click a script in storage management to edit its calculator copy. Use Save As to keep a local copy. If the files have diverged, save them separately and compare before replacing either one.
