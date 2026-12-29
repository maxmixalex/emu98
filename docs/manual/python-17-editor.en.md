# Editor

[CASIO Python](python.en.md) » [Using the calculator and Emu98](python-using.en.md) » Editor  |  [Previous](python-transfer.en.md)  |  [Next](python-18-debug.en.md)

## Source navigation

These built-in shortcuts apply while the source editor has focus.

| Action | Control |
| --- | --- |
| Request suggestions | Ctrl+Space |
| Show signature and active parameter | Enter arguments inside a call |
| Inspect inferred type and documentation | Hover over a name |
| Go to definition | Ctrl+click an underlined name or press F12 |
| Toggle breakpoint | F9 or click the gutter |
| Request parameter hints | Ctrl+Shift+Space |
| Cycle through available overloads | Alt+↑ / Alt+↓ |
| Adjust font size | Ctrl+wheel |
| Restore default font size | Ctrl+0 |

## Static types and live values

The editor uses Astral ty to analyze source and visible modules. The inferred type of a local may vary between branches. For objects known only at run time, pause and inspect the [current frame](python-18-debug.en.md). Type hints do not install modules on the calculator.

## Color schemes

Select a scheme per language on the editor page in settings. The scheme manager reads and writes `.e98editor` files. TextMate rules can specify a foreground color and font styles such as `bold` and `italic` for a scope.

## Inlay type hints

Enable inlay type hints under **Settings → Editor → Python**. Open the current CASIO Python scheme under **Color schemes** to change hint foreground, background and font style. Hints follow analysis and are excluded from copied text, searches and program transfers.

## Module name completion

Following `from` and `import` the editor offers [calculator modules](python-01-files.en.md) and ordinary `.py` files beside the script. The analyzer reads `.pyi` declarations for type information. A declaration alone does not create a transferable dependency.

## Fonts and themes

The scheme manager can assign installed fonts to ordinary text, comments, functions, parameters and inline type hints separately. Unset categories inherit the text font. If a font is absent on another computer the editor uses a fallback. These choices affect display only.

An `.e98editor` file uses `fontName` for the font family and `fontStyle` for styling. To compare one token category, copy a built-in Catppuccin or Rosé Pine scheme to a user scheme and edit the copy.
