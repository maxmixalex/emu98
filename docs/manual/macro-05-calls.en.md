# 5. Procedure definitions and calls

```text
sub_def   ::= "SUB" name nl suite "END SUB" nl
call_stmt ::= "CALL" name
stop_stmt ::= "STOP"
```

## SUB

```text
SUB name
    statements
END SUB
```

Declare a parameterless procedure at file scope. Sequential execution skips the declaration. A call may precede its definition. Each [identifier](macro-01-source.en.md) must be unique within the file.

## CALL

`CALL name`

Save the position of the next line and enter the named procedure. END SUB resumes at that position. At most 16 calls may be active. There are no locals, argument lists or return values.

**Errors**　Undefined targets, duplicate or nested declarations and direct or indirect recursion fail before execution, even in an IF block that would be skipped.

## STOP

`STOP`

End playback and discard every return position. To skip only part of a procedure, guard it with [IF](macro-04-branches.en.md#if). Reaching the end of the file also ends playback.

## Example and execution trace

Start on a blank RUN-MAT input line.

```basic
CALL Enter
TAP EXE

SUB Enter
    IF Calc.IsOn THEN
        TAP 2
        TAP +
        TAP 3
    END IF
END SUB
```

When awake, line 1 enters Enter and taps 2, + and 3. END SUB returns to line 2 and EXE evaluates the sum to 5. Inserting STOP after line 8 prevents that EXE. When asleep, the IF body is skipped but the caller still sends EXE.

[Table of contents](macro.en.md)　[‹ Conditional statements](macro-04-branches.en.md)　[Full grammar and implementation limits ›](macro-06-grammar.en.md)
