# 17. Editing and navigation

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

[Table of contents](python.en.md)　[‹ Annotations and static analysis](python-16-types.en.md)　[Multi-file debugging ›](python-18-debug.en.md)
