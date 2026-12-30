# 1. Your first keyboard macro

Create an e98 BASIC file in the program editor. Source files use UTF-8 text and the extension `.e98bas`. Switch the calculator to RUN-MAT with an empty input line.

## Entering an expression

```basic
' RUN-MAT
TAP 3
TAP +
TAP 4
TAP EXE
```

Running the program sends [[key:3]], [[key:+]], [[key:4]] and [[key:EXE]] in order. The calculator displays 7. A single quote starts a comment. Each `TAP` presses and releases a key named on the calculator. Changing a computer keyboard shortcut leaves the program’s choice of keys intact.

Change `TAP +` to `TAP *` and replay from the same empty input line. The result becomes 12. The running calculator application interprets the keys. Running the macro in a file list would operate that list instead.

## Tapping, holding and waiting

```basic
TAP MENU
WAIT 500ms
HOLD RIGHT FOR 0.3s
```

After [[key:MENU]] the program waits half a second, then holds [[key:RIGHT]] for 300 milliseconds. `WAIT` gives the calculator time to process earlier input. The interval specified by `HOLD` is spent with the key down. For a single cursor step, change the last line to `TAP RIGHT`.
