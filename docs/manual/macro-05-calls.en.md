# 4. Procedures and termination

## SUB and CALL

```text
sub_def ::= "SUB" name nl suite "END SUB" nl
call    ::= "CALL" name
```

Define `SUB` only at file scope, once per name. A `CALL` can precede the definition. A call saves the position of the following statement and transfers control into the body. `END SUB` restores the most recently saved position. Procedures take no arguments and return no value.

```basic
CALL Twice
TAP EXE

SUB Twice
    CALL Number
    TAP +
    CALL Number
END SUB

SUB Number
    TAP 6
END SUB
```

Inside `Number` two return positions are active. Its two invocations occur successively, so the maximum depth remains two. Both direct and indirect recursion are errors.

## STOP

`STOP` terminates execution, including every outstanding call. To continue in the caller let execution reach `END SUB`.

```basic
CALL RequireGIII
TAP MENU
SUB RequireGIII
    IF Calc.Rom.Series <> "GIII" THEN
        STOP
    END IF
END SUB
```

Only a GIII returns from the procedure to tap [[key:MENU]]. In a test, assertions already executed still count when `STOP` is reached.
