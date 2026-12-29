# Using the interactive shell

[CASIO Python](python.en.md) » [Using the calculator and Emu98](python-using.en.md) » Using the interactive shell  |  [Previous](python-files.en.md)  |  [Next](python-transfer.en.md)

## Starting and leaving a session

Press F4 (SHELL) in the file list to open a prompt. Running a script also opens the shell. Enter a single expression or command and press EXE. Omit the `>>>` prompt when entering or pasting code.

```text
>>> import math
>>> math.sqrt(81)
9.0
>>> n = 6
>>> n * (n + 1) // 2
21
```

Assignment produces no display. The import binds the name `math`. Leave and reopen the shell. Entering only `math.sqrt(81)` now fails because that name was cleared.

## History and the heap

Use up and down to select a history line and left and right to inspect a long line. EXE copies the selected line to the prompt. Edit it, then press EXE again to run it. The history contains both commands and output.

The text history survives a change of screens within PYTHON. Leaving the shell discards objects and bindings on the heap. On reentry, `SHELL Initialized` indicates a fresh session. Entering another calculator mode clears the text history as well.

| Item | fx-9750GIII and fx-9860GIII 3.50 |
| --- | --- |
| Command line | 127 characters, excluding the prompt |
| Output line | 255 characters |
| History | 100 lines in addition to the prompt |

## Interrupting execution

Press AC/ON during execution to request an interrupt. An uncaught `KeyboardInterrupt` ends the computation and returns to the prompt. Catch a specific exception such as `ValueError` when checking input. A bare `except:` can intercept an interrupt too.
