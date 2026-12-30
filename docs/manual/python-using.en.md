# Using Python in Emu98

Run a stored program from the calculator file list or send a local source file to storage memory in Emu98. Both paths execute the code in the current ROM. Static analysis runs on the host computer.

<a id="section-1"></a>

## Where your program lives

| Location | Contents | Lifetime |
| --- | --- | --- |
| Host directory | Entry script, modules and optional `.pyi` declarations | Stored on disk after saving |
| Storage memory | Calculator-readable `.py` files | Preserved after leaving PYTHON |
| Shell | Names, functions and loaded modules | Cleared when leaving the shell |

Saving, transferring and importing are separate operations. For example, suppose `main.py` prints `arith.twice(5)`. Editing `arith.py` on the computer changes the next transfer once you save the module. The copy in storage memory still contains the previous calculation. A function already loaded in the shell continues to use its old body even after that file has been replaced.

| Task | Starting point | Available results |
| --- | --- | --- |
| Evaluate an expression | Press [[key:F4]] (SHELL) in the file list | The value and names in the session |
| Run a stored file | Select it in the file list and press [[key:F1]] (RUN) | Output and the interactive shell after the script ends |
| Debug a local project | Save modules on the computer and press F5 in the entry script | Breakpoints in the entry and modules, frames and local variables |
| Keep calculator edits | Open the stored file in the storage manager and use Save As | An independent source file on the computer |

For example, after `import math` in the shell, evaluating `math.sqrt(9)` gives `3.0`. A file containing just the second line will lack a binding for `math` in a new session. A self-contained script includes the imports and initial values it needs. The same program then supplies the names for a launch from the file list or a debugging session started from the computer.

<a id="section-2"></a>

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
  - [Find and replace](python-17-editor.en.md#section-7)

- [Debugger](python-18-debug.en.md)
  - [Start and control execution](python-18-debug.en.md#section-1)
  - [Inspect the call stack](python-18-debug.en.md#section-2)
  - [Tracing a failure across files](python-18-debug.en.md#section-3)
  - [Conditional breakpoints](python-18-debug.en.md#section-4)

- [Calculator Programming Examples](python-recipes.en.md)
- [Type annotations](python-16-types.en.md)
  - [Function annotations](python-16-types.en.md#section-1)
  - [Literal](python-16-types.en.md#section-2)
  - [Runtime boundaries](python-16-types.en.md#section-3)
  - [Module stubs](python-16-types.en.md#section-4)

- [Versions and compatibility](python-versions.en.md)
  - [Available modules](python-versions.en.md#section-1)
  - [Porting from desktop Python](python-versions.en.md#section-2)
  - [Choosing an entry point](python-versions.en.md#section-3)
  - [Documentation sources](python-versions.en.md#section-4)
