# 1. Source files and lexical analysis

A macro occupies one UTF-8 text file with the extension `.e98macro`. Its contents consist of executable statements and [procedure definitions](macro-05-calls.en.md#sub). Playback starts at the beginning of the file and proceeds in source order. It skips over each procedure definition. Only a `CALL` enters a procedure body.

## 1.1. Lines and white space

Both LF and CRLF terminate a line. The last line may end at the end of the file. Empty lines and lines containing only white space produce no operations, but still count towards the line number. In the preview, the editor and diagnostic messages, the first line is line 1.

Each simple statement occupies one line. White space separates keywords from their arguments. A run of spaces and tabs between words is equivalent to a single space. Indentation makes the structure easier to read. Pairs of statements such as `IF` and `END IF` delimit blocks.

```basic
IF Calc.IsOn THEN
    TAP 7
    TAP EXE
END IF
```

Removing the indentation before the two `TAP` statements leaves the meaning unchanged. Writing them as `TAP 7 : TAP EXE` is an error. A statement cannot continue onto the next line either.

## 1.2. Comments

An apostrophe (`'`) introduces a comment that extends to the end of the line. A comment can occupy a line of its own or follow a statement. The opening comment of a recording is a convenient place to document the starting screen and input mode.

```basic
' RUN-MAT, empty input line
TAP 1
TAP /
TAP 3
TAP EXE  ' The display format depends on the input/output settings.
```

[Series names](macro-04-branches.en.md) use double quotes. In `CASE 'GII'` everything from the first apostrophe onwards is a comment, leaving `CASE` without an argument.

## 1.3. Names and keywords

A procedure name consists of letters, numbers and underscores. A decimal digit cannot be the first character. Letters may come from different alphabets. A name occupies at most 64 UTF-16 code units and may be defined only once per file.

Keywords, properties, series names, key names, units and procedure names are case-insensitive. `CALL EnterValue` and `call entervalue` call the same procedure. The following names are reserved and cannot name a procedure.

```text
AND     CALL    CASE    Calc    END     FOR     HOLD
IF      SELECT  STOP    SUB     TAP     THEN    WAIT
```

A key name has its special meaning in the key position of a `TAP` or `HOLD` statement. In `TAP 1`, `1` denotes a digit key. In `WAIT 1s` it is part of a duration. There are no assignable variables or arithmetic expressions in a macro. To enter `1+2`, write the individual [keystrokes](macro-02-keys.en.md#tap).

## 1.4. Editing a file

User macros live in the `macro` subdirectory of the personal data directory. The file name without the extension supplies the macro name. Built-in macros are read-only. Choose **Save as** in the macro manager to make an editable copy.

| Operation | Editor shortcut |
| --- | --- |
| Complete a name | Ctrl+Space |
| Show parameter hints | Ctrl+Shift+Space |
| Cycle through available signatures | Alt+↑, Alt+↓ |
| Go to a procedure definition | F12 |
| Go to a line | Ctrl+G |
| Go to a diagnostic | F8 |
| Save or save a copy | Ctrl+S, Ctrl+Shift+S |
| Change or reset the font size | Ctrl+wheel, Ctrl+0 |
