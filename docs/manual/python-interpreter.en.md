# 2. Using the Python Interpreter

<a id="section-1"></a>

## 2.1. Invoking the Interpreter

Choose PYTHON from the main menu. The interpreter can read and execute commands interactively from the keyboard, or read and execute a script from a file. At the file list press [[key:F4]] (SHELL) to enter commands or select a file and press [[key:F1]] (RUN) to run a script.

<a id="section-2"></a>

## 2.2. Interactive Mode

When commands are entered and executed at a terminal, the interpreter is said to be in *interactive mode*. In this mode it prompts for the next command with the *primary prompt*, usually three greater-than signs (`>>>`). Submit the current line with [[key:EXE]].

```pycon
>>> the_world_is_flat = True
>>> if the_world_is_flat: print("Be careful not to fall off!")
Be careful not to fall off!
```

The interpreter remembers the value assigned to `the_world_is_flat` on the first line. Within the same session you can assign a new value to it and execute the same [`if`](python-07-flow.en.md#section-1) statement again.

```pycon
>>> the_world_is_flat = False
>>> if the_world_is_flat: print("Be careful not to fall off!")
```

The condition is now false. The interpreter skips [`print`](python-11-builtins.en.md#api-print) and displays the next prompt. Use [[key:UP]] or [[key:DOWN]] to select a line from the history and [[key:EXE]] to copy it to the input line. The history includes both commands and results.

<a id="section-3"></a>

## 2.3. Running a Script from a File

A compound statement may extend over several lines. For example, here is an [`if`](python-07-flow.en.md#section-1) statement.

```python
the_world_is_flat = True
if the_world_is_flat:
    print("Be careful not to fall off!")
```

```text
Be careful not to fall off!
```

On the calculator, write the three lines above in a file. Press [[key:EXIT]] to return to the file list and [[key:F3]] (NEW) to create `world.py`. Enter the source, then press [[key:F2]] (RUN) in the editor. The result appears in the SHELL. You can now enter `the_world_is_flat` to inspect its value.

The interpreter returns to the prompt when a program finishes. Pressing [[key:AC/ON]] during execution requests an interrupt, which raises [`KeyboardInterrupt`](python-12-types-exceptions.en.md#api-KeyboardInterrupt). If the program leaves it unhandled, the interpreter displays the exception and returns to the prompt.

Leaving the SHELL clears the objects and name bindings of the session. History lines may remain visible after reopening it, but modules must be imported and variables defined again. Include the necessary imports in each program file. See [Interactive SHELL](python-shell.en.md).

<a id="section-4"></a>

## 2.4. Source Code Encoding

By default, Python source files are treated as encoded in UTF-8. On the calculator use only ASCII characters, including in comments and string literals. The built-in editor converts tabs to pairs of spaces.

The editor’s line count and line length limits are independent of the interpreter’s available memory. Some files can be run from the list but cannot be edited on the calculator. See [Transferring files](python-transfer.en.md) and [Creating files](python-files.en.md).
