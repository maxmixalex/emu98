# Editor

<a id="section-1"></a>

## Source navigation

These built-in shortcuts apply while the source editor has focus.

| Action | Control |
| --- | --- |
| Open the reference for the current symbol | F1 |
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

To check a call from start to finish, save the following script. In the second line, request completion immediately after `cp.` and choose `draw_string`. Inside its parentheses, move across the commas and compare the highlighted parameter with each argument.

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

The dictionary lookup admits a missing value. The early return handles that case before the string method is called. Compare hover information at the assignment and the call. For the two actual values, stop at the conditional and inspect `label` on successive visits. The final output is `a ?`.

<a id="section-3"></a>

## Color schemes

Select a scheme per language on the editor page in settings. The scheme manager reads and writes `.e98editor` files. TextMate rules can specify a foreground color and font styles such as `bold` and `italic` for a scope.

<a id="section-4"></a>

## Inlay type hints

Enable inlay type hints under **Settings → Editor → Python**. Open the current CASIO Python scheme under **Color schemes** to change hint foreground, background and font style. Hints follow analysis and are excluded from copied text, searches and program transfers.

<a id="section-5"></a>

## Module name completion

Following `from` and `import` the editor offers [calculator modules](python-01-files.en.md) and ordinary `.py` files beside the script. The analyzer reads `.pyi` declarations for type information. A declaration alone does not create a transferable dependency.

A module alias changes the spelling at the use site. After `import math as m`, request members on `m.`. After `from math import sqrt`, type `sqrt(` directly. Saving a new local module alongside the entry gives it a directory from which the editor can discover its siblings. For a name that resolves in the editor but fails on the calculator, compare the declaration with the [transfer set](python-10-modules.en.md#section-4).

With a Graph 35+E II ROM selected, typing `forw` can offer `forward` from the turtle module. Accepting the automatic import adds `from turtle import forward` and provides the function name at the insertion point. When no ROM is loaded, the editor also offers these model-specific modules. Loading an fx-9750GIII or fx-9860GIII ROM narrows the choices to the corresponding libraries.

<a id="section-6"></a>

## Fonts and themes

The scheme manager can assign installed fonts to ordinary text, comments, functions, parameters and inline type hints separately. Unset categories inherit the text font. If a font is absent on another computer the editor uses a fallback. These choices affect display only.

An `.e98editor` file uses `fontName` for the font family and `fontStyle` for styling. To compare one token category, copy a built-in Catppuccin or Rosé Pine scheme to a user scheme and edit the copy.
