# 1. Lexical analysis

```text
name       ::= (letter | "_") (letter | digit | "_")*
comment    ::= "'" non_newline*
line       ::= [statement] [comment] newline
```

Choose **Tools → Keyboard macros → Manage keyboard macros**. Create a macro or save a private copy of a built-in one. Files use the `.e98macro` extension in the `macro` folder under the personal data directory. The file stem supplies the name.

## Macro editor shortcuts

These built-in shortcuts apply while the source editor has focus.

| Task | Key |
| --- | --- |
| Complete, go to procedure definition | Ctrl+Space, F12 |
| Request parameter hints | Ctrl+Shift+Space |
| Cycle through available overloads | Alt+↑ / Alt+↓ |
| Adjust font size | Ctrl+wheel |
| Restore default font size | Ctrl+0 |

## One statement per line

Use UTF-8 with LF or CRLF line endings. Blank lines and indentation have no effect. Separate words with spaces or tabs. A single quote starts a **comment** that runs to the end of the line. Keywords, properties, series values, keys and procedure names ignore case.

```basic
' RUN-MAT
TAP 7
TAP EXE  ' 7
```

Each statement fits on one line. A colon cannot join statements. Opening and closing lines delimit blocks. See the [grammar](macro-06-grammar.en.md).

## Procedure names

Begin with a letter or underscore. Subsequent characters can also be digits. The maximum length is 64 UTF-16 code units. Define each name once. The following names are reserved.

```text
Calc TAP HOLD FOR WAIT IF AND THEN END
SELECT CASE STOP SUB CALL
```

[Table of contents](macro.en.md)　[Key events ›](macro-02-keys.en.md)
