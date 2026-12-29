# Using the interactive shell

<a id="section-1"></a>

## Starting and leaving a session

Press [[key:F4]] (SHELL) in the file list to open a prompt. Running a script also opens the shell. Enter a single expression or command and press [[key:EXE]]. Omit the `>>>` prompt when entering or pasting code.

```text
>>> import math
>>> math.sqrt(81)
9.0
>>> n = 6
>>> n * (n + 1) // 2
21
```

Assignment produces no display. The import binds the name `math`. Leave and reopen the shell. Entering only `math.sqrt(81)` now fails because that name was cleared.

The shell displays a representation of an expression's result unless the result is `None`. A call to `print` produces its own output and returns `None`. Text displayed as an expression includes quotes, which makes leading and trailing spaces visible.

```text
>>> word = " A "
>>> word
' A '
>>> len(word)
3
>>> answer = print(word.strip())
A
>>> answer is None
True
```

To test a calculation in stages, assign the intermediate result and inspect it before changing the next expression. After `a = [3, 1]`, the call `a.sort()` produces no output. Enter `a` to see `[1, 3]`. Assigning the result of `sort` back to `a` would replace the list reference with `None`.

<a id="section-2"></a>

## History and the heap

Use [[key:UP]] and [[key:DOWN]] to select a history line and [[key:LEFT]] and [[key:RIGHT]] to inspect a long line. [[key:EXE]] copies the selected line to the prompt. Edit it, then press [[key:EXE]] again to run it. The history contains both commands and output.

The text history survives a change of screens within PYTHON. Leaving the shell discards objects and bindings on the heap. On reentry, `SHELL Initialized` indicates a fresh session. Entering another calculator mode clears the text history as well.

| Item | fx-9750GIII and fx-9860GIII 3.50 |
| --- | --- |
| Command line | 127 characters, excluding the prompt |
| Output line | 255 characters |
| History | 100 lines in addition to the prompt |

Recalling a command copies its text. Running it evaluates that text against the current bindings. Recall `n * (n + 1) // 2` after assigning `n = 10` and the result becomes `55`. In a new session the same recalled line raises `NameError` until you assign `n` again.

<a id="section-3"></a>

## Interrupting execution

Press [[key:AC/ON]] during execution to request an interrupt. An uncaught `KeyboardInterrupt` ends the computation and returns to the prompt. Catch a specific exception such as `ValueError` when checking input. A bare `except:` can intercept an interrupt too.

An interrupt unwinds active calls. It leaves completed assignments and mutations in effect. If a loop was appending measurements to a list, an interruption can leave a partial sample. Clear the list or start a new session before repeating a run that assumes an empty sample. See [cleanup on exit](python-09-errors.en.md#section-5) for restoring temporary state.
