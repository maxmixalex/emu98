# 5. Procedures and termination

A procedure gives a name to a sequence of actions that occurs more than once. Each call executes the same definition and resumes on the line following the call.

To calculate `12 × 12` on an empty RUN-MAT input line, put the two keystrokes that enter the number in a procedure.

```basic
CALL Enter12
TAP *
CALL Enter12
TAP EXE

SUB Enter12
    TAP 1
    TAP 2
END SUB
```

The first time execution reaches `END SUB` it returns to `TAP *`. The second time it returns to `TAP EXE`. The calculator displays `144`. When the main program reaches `SUB Enter12` it skips the entire definition and arrives at the end of the file. There is no third entry of `12` after the result.

## SUB

```text
SUB name
    statements
END SUB
```

`SUB` defines a procedure without parameters in the current file. A definition must appear at the top level and may precede or follow the first call. Its name follows the [lexical rules](macro-01-source.en.md), is visible throughout the file and must be unique within it. There are no calls across files, formal parameters, local variables or return values.

A procedure can contain key statements, delays, conditional statements and calls to other procedures. To run a procedure on just one series, put the `CALL` inside the appropriate [`CASE`](macro-04-branches.en.md#select-case) and leave the `SUB` definition at the top level.

## CALL

`CALL name`

The interpreter saves the location of the next statement and transfers control to the first line of the named procedure. At `END SUB` it restores the most recently saved location and resumes there. Consecutive calls to the same procedure need just one return location at a time. When one procedure calls another, both calls have pending returns.

```basic
CALL Product
TAP EXE

SUB Product
    CALL Factor
    TAP *
    CALL Factor
END SUB

SUB Factor
    TAP 6
END SUB
```

The deepest path runs from the main program through `Product` to `Factor` and uses two return locations. Calls can nest up to 16 levels. Direct and indirect recursion are both invalid. Emu98 reports undefined names, duplicate definitions and cyclic calls before playback, even when the calls occur in an unselected branch.

## STOP

`STOP`

Terminate the entire macro immediately. Control never returns to a caller, regardless of how many calls are pending. To finish a procedure and let its caller continue, arrange for execution to reach `END SUB`.

```basic
CALL CheckSeries
TAP MENU

SUB CheckSeries
    IF Calc.Rom.Series <> "GIII" THEN
        STOP
    END IF
END SUB
```

On a GIII, `CheckSeries` reaches `END SUB` and the main program proceeds to tap [[key:MENU]]. On any other series `STOP` ends playback. A procedure of this form can group several checks at the beginning of a macro. For a single sequence of model-specific keystrokes, one `CASE` is usually shorter.
