# Procedures and termination

| Statement | Control flow |
| --- | --- |
| **SUB** `name` | Declare a parameterless procedure at file scope. Normal execution skips its definition. |
| **CALL** `name` | Jump to the first instruction in the named procedure. |
| **END SUB** | Return to the line after the call. |
| **STOP** | End the whole macro, including any enclosing calls. |

A definition can precede or follow its calls. Procedures can call other procedures up to 16 calls deep. Both direct and indirect recursion are rejected before playback.

## Example — calculate while powered on

Start on a blank input line in RUN or RUN-MAT. The macro evaluates `2+3` if the display is on. Otherwise it skips the call. The main program ends at the end of the file.

```basic
IF Calc.IsOn THEN
    CALL Add
END IF

SUB Add
    TAP 2
    TAP +
    TAP 3
    TAP EXE
END SUB
```

To skip some operations inside a procedure, put them inside [IF](macro-04-branches.en.md). STOP inside a procedure also terminates the main program.

[Contents](macro.en.md)　[‹ Conditions and families](macro-04-branches.en.md)　[Recording and diagnostics ›](macro-06-playback.en.md)
