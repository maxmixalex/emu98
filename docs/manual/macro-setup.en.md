# Playing one macro on several series

## Separating common steps from different keys

Suppose a RUN-MAT entry should be 101, 201 or 301 depending on the series. Put only the differing first digit in each `CASE` and leave the other digits and the confirmation key outside the selection.

```basic
IF Calc.IsOn THEN
    SELECT CASE Calc.Rom.Series
        CASE "G"
            TAP 1
        CASE "GII"
            TAP 2
        CASE "GIII"
            TAP 3
    END SELECT
    CALL Finish
END IF

SUB Finish
    TAP 0
    TAP 1
    TAP EXE
END SUB
```

## Checking branch boundaries

The outer `IF` skips the entire sequence when the calculator is off. Moving `CALL Finish` after `END IF` would send the last three keys even when off. Similarly, removing the first-generation `CASE` would leave a powered-on first-generation calculator with just `01` and the confirmation key.

Menu entries can vary by series. Put the menu-specific steps in the branches and keep the common continuation after `END SELECT`.
