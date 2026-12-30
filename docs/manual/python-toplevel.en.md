# 9. Top-level components

The entry point determines how source is read, which namespace is used and when results appear. Files, interactive commands and evaluation functions share the [lexical rules](python-02-lexical.en.md) but accept different grammatical units.

| Entry point | Unit of input | Result |
| --- | --- | --- |
| RUN in the file list | Module | Executes the module body, then displays the shell |
| SHELL | One interactive command | Displays expression results other than `None` |
| `eval` | Expression | Returns the value of the expression |
| `exec` | Sequence of statements | Returns `None` |

<a id="section-1"></a>

## 9.1. Complete programs

Select a file in the PYTHON file list and press [[key:F1]] (RUN). For example, when you run `area.py` the interpreter executes the file under the module name `area`. Top-level assignments, definitions and imports bind names in its global namespace. Each imported module has its own global namespace.

```python
from math import pi

def area(r):
    return pi * r ** 2

print(__name__)
print(round(area(2), 3))
```

Save the program as `area.py` and run it. It prints `area` and then `12.566`. Renaming the file changes the first line. A suite guarded by `if __name__ == "__main__":` does not run with this entry point. To share `area` between programs, move the definition to a separate module so that importing it does not print the test results. See [module initialization](python-10-modules.en.md#section-2).

The name `__file__` records the source file name. For example, running `A.py` from the root of storage memory on fx-9860GIII OS 3.50 gives `"A.py"` for `__file__` and `"A"` for `__name__`. If the same definition is moved to `areas.py`, importing the resulting function preserves its use of the defining module's global namespace.

<a id="section-2"></a>

## 9.2. File input

```text
file ::= (NEWLINE | statement)* ENDMARKER
```

An empty file is valid input. The end of the file terminates the last logical line and closes any remaining indented suites. It cannot supply missing syntax. For example, `if ready:` still requires a statement, and an opening parenthesis still requires a matching closing parenthesis.

The interpreter compiles the whole module first. A syntax error in the final statement prevents even the first statement from running. If the final statement raises an exception at run time, earlier output and mutations have already taken place. [exec](python-11-builtins.en.md#api-exec) also accepts file input.

<a id="section-3"></a>

## 9.3. Interactive input

Press [[key:F4]] (SHELL) in the file list. In the transcript below, `>>>` is the prompt. Enter only the text to its right and press [[key:EXE]] after each command.

```text
>>> samples = [7, 9]
>>> samples.append(11)
>>> samples
[7, 9, 11]
>>> sum(samples) / len(samples)
9.0
```

Assignment creates a binding. `append` changes the list and returns `None`, so the second command also produces no result line. The next two commands use the binding from the same session. To obtain the same output in a file, pass the last two expressions separately to [print](python-11-builtins.en.md#api-print).

Leaving the shell clears its bindings. Save a program with indented suites in a file to run it again. For command history, line length and interruption, see [Using the interactive shell](python-shell.en.md).

<a id="section-4"></a>

## 9.4. Expression input

```text
eval_input ::= expressions NEWLINE* ENDMARKER
```

[eval](python-11-builtins.en.md#api-eval) accepts an expression list. A trailing comma turns a single expression into a one-element tuple. Ordinary assignment is a statement and raises `SyntaxError` here. `exec` can perform an assignment without returning the assigned value to its caller.

```python
scope = {"r": 3}
print(eval("r, r*r", scope))
result = exec("d = 2*r", scope)
print(result, scope["d"])
```

The first line reads `(3, 9)` and the second reads `None 6`. Both calls use the same dictionary. For converting decimal digits entered at the keyboard, use [int](python-11-builtins.en.md#api-int).

The enclosing call to `eval` and the expression in its string are separate units of compilation. The caller can catch a syntax error in the inner expression. With an unclosed quote in the enclosing call itself, execution would never reach the `try`.

```python
for source in ["3 + 4", "3 +", "5 // 0"]:
    try:
        print(eval(source))
    except SyntaxError:
        print("expression incomplete")
    except ZeroDivisionError:
        print("zero divisor")
```

The first item returns 7. The second lacks a right operand and fails while the expression is being read. The third is a complete expression and fails during floor division. The enclosing block containing both handlers has already been compiled and each subsequent iteration starts by fetching a new `source`.
