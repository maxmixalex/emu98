# Using the calculator and Emu98

[CASIO Python](python.en.md) » Using the calculator and Emu98  |  [Previous](python-draw.en.md)  |  [Next](python-files.en.md)

Run a stored program from the calculator file list or send a local source file to storage memory in Emu98. Both paths execute the code in the current ROM. Static analysis runs on the host computer.

## Where your program lives

| Location | Contents | Lifetime |
| --- | --- | --- |
| Host directory | Entry script, modules and optional `.pyi` declarations | Stored on disk after saving |
| Storage memory | Calculator-readable `.py` files | Preserved after leaving PYTHON |
| Shell | Names, functions and loaded modules | Cleared when leaving the shell |

## Procedures

- [Creating and running a script](python-files.en.md)
  - [Create a file](python-files.en.md#section-1)
  - [Edit and save](python-files.en.md#section-2)
  - [Run and locate errors](python-files.en.md#section-3)

- [Using the interactive shell](python-shell.en.md)
  - [Starting and leaving a session](python-shell.en.md#section-1)
  - [History and the heap](python-shell.en.md#section-2)
  - [Interrupting execution](python-shell.en.md#section-3)

- [Exchanging files and deploying projects](python-transfer.en.md)
  - [File format](python-transfer.en.md#section-1)
  - [Placing modules](python-transfer.en.md#section-2)
  - [Sending a project from the computer](python-transfer.en.md#section-3)

- [Editor](python-17-editor.en.md)
  - [Source navigation](python-17-editor.en.md#section-1)
  - [Static types and live values](python-17-editor.en.md#section-2)
  - [Color schemes](python-17-editor.en.md#section-3)
  - [Inlay type hints](python-17-editor.en.md#section-4)
  - [Module name completion](python-17-editor.en.md#section-5)
  - [Fonts and themes](python-17-editor.en.md#section-6)

- [Debugger](python-18-debug.en.md)
  - [Start and control execution](python-18-debug.en.md#section-1)
  - [Inspect the call stack](python-18-debug.en.md#section-2)
  - [Tracing a failure across files](python-18-debug.en.md#section-3)
