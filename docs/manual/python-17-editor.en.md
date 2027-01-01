# Editor

![AREA.py open in the program editor with a breakpoint on line 4](images/program.en.png)

<a id="section-1"></a>

## Source navigation

These built-in shortcuts apply while the source editor has focus.

| Action | Control |
| --- | --- |
| Open the reference for the current symbol | F1 |
| [Find and replace](python-17-editor.en.md#section-7) | Ctrl+F / Ctrl+H |
| Request suggestions | Ctrl+Space |
| Visit the next or previous diagnostic | F8 / Shift+F8 |
| Indent or unindent selected lines | Tab / Shift+Tab |
| Show signature and active parameter | Enter arguments inside a call |
| Inspect inferred type and documentation | Hover over a name |
| Go to definition | Ctrl+click an underlined name or press F12 |
| Toggle breakpoint | F9 or click the gutter |
| Request parameter hints | Ctrl+Shift+Space |
| Cycle through available overloads | Alt+↑ / Alt+↓ |
| Adjust font size | Ctrl+wheel |
| Restore default font size | Ctrl+0 |

An import establishes the starting point for member completion. Here `cp` is an alias for `casioplot`. After `cp.` on the second line, `draw_string` is among the available members. Inside the call's parentheses, signature help identifies the parameter corresponding to the current argument.

```python
import casioplot as cp
cp.draw_string(2, 3, "A", (0, 0, 0), "large")
cp.show_screen()
```

The three zeros form one argument. The fourth argument is a color, the fifth a size. Replacing the tuple with three separate zeros changes the number of arguments even though all three numbers are still present. A signature describes the outer call. Commas inside nested parentheses belong to that nested expression.

F1 opens the language overview if there is no reference entry for the symbol. Use F12 for a definition in your project. For diagnostics, move to the first affected statement and inspect the associated message. A missing delimiter can produce further diagnostics on later lines. Correct the earliest syntax error and allow analysis to refresh before working through the rest.

<a id="section-2"></a>

## Static types and live values

The editor uses Astral ty to analyze source and visible modules. The inferred type of a local may vary between branches. For objects known only at run time, pause and inspect the [current frame](python-18-debug.en.md). Type hints do not install modules on the calculator.

```python
def read_label(code):
    labels = {1: "A", 2: "B"}
    label = labels.get(code)
    if label is None:
        return "?"
    return label.lower()

print(read_label(1), read_label(3))
```

The result of `labels.get(code)` can be a string or `None` for a missing key. Hover over `label` at its assignment to see the alternatives. At `return label.lower()` the earlier branch has excluded `None` and the applicable members are the string methods. The two calls yield `"a"` and `"?"` respectively.

<a id="section-3"></a>

## Color schemes

Select a scheme per language on the editor page in settings. The scheme manager reads and writes `.e98editor` files. TextMate rules can specify a foreground color and font styles such as `bold` and `italic` for a scope.

<a id="section-4"></a>

## Inlay type hints

Enable inlay type hints under **Preferences -> Editor -> Python**. Open the current MicroPython scheme under **Color schemes** to change hint foreground, background and font style. Hints follow analysis and are excluded from copied text, searches and program transfers.

An inlay displays an inference. For example, `count` in `count = 3` is an integer, while `avg` in `avg = total / count` is normally a float even if the two integers divide evenly. Writing the displayed type into the source as `count: int = 3` changes the grammar of the program. See [runtime limitations](python-16-types.en.md#section-3) for variable annotations on the calculator.

<a id="section-5"></a>

## Module name completion

Following `from` and `import` the editor offers [calculator modules](python-01-files.en.md) and ordinary `.py` files beside the script. The analyzer reads `.pyi` declarations for type information. A declaration alone does not create a transferable dependency.

A module alias changes the spelling at the use site. After `import math as m`, request members on `m.`. After `from math import sqrt`, type `sqrt(` directly. Saving a new local module alongside the entry gives it a directory from which the editor can discover its siblings. For a name that resolves in the editor but fails on the calculator, compare the declaration with the [transfer set](python-10-modules.en.md#section-4).

Completion follows the libraries on the current calculator. When `turtle` is available, type `forw` and accept `forward` to complete the name and add `from turtle import forward` at the top of the file. Without a ROM, the list includes modules from all supported calculators.

A name can have several origins. The statement `from math import sqrt as root` binds `root` to a directly callable function. The statement `import math as root` binds a module, requiring `root.sqrt(9)`. After changing an import, use F12 for a project definition or F1 for a built-in function's parameters to distinguish the object denoted by the name.

<a id="section-6"></a>

## Fonts and themes

The scheme manager can assign installed fonts to ordinary text, comments, functions, parameters and inline type hints separately. Unset categories inherit the text font. If a font is absent on another computer the editor uses a fallback. These choices affect display only.

An `.e98editor` file uses `fontName` for the font family and `fontStyle` for styling. To compare one token category, copy a built-in Catppuccin or Rosé Pine scheme to a user scheme and edit the copy.

<a id="section-7"></a>

## Find and replace

Press Ctrl+F to search the current file or Ctrl+H to show the replacement field. F3 moves to the next match and Shift+F3 to the previous one. In the replacement field, Enter replaces the current match and Ctrl+Alt+Enter replaces all matches. Esc returns to the source.

The find bar offers case, whole-word and regular expression options. To change names such as `sample_12` and `sample_37` to `reading_12` and `reading_37`, enable regular expressions, search for `sample_([0-9]+)` and replace with `reading_$1`. The replacement uses `$1` for the text matched by the first capturing group.
