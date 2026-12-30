# 2. Conditional execution and reusable input

## Checking the power state

```basic
IF Calc.IsOn THEN
    TAP MENU
    WAIT 0.5s
END IF
```

When execution reaches `IF`, Emu98 reads the power state. The two indented statements run if the calculator is on and are skipped together if it is off. Indentation makes the group easy to see. `THEN` and `END IF` delimit it.

## Naming a sequence

Calculating `25×25` in RUN-MAT requires the same pair of digits twice. Put the two steps for entering 25 at the end of the file and give them the name `Enter25`.

```basic
IF Calc.IsOn THEN
    CALL Enter25
    TAP *
    CALL Enter25
    TAP EXE
END IF

SUB Enter25
    TAP 2
    TAP 5
END SUB
```

After the first `END SUB` the next step presses the multiplication key. After the second, [[key:EXE]] displays 625. When normal execution reaches the `SUB` definition, it skips the definition as a whole. Change either digit there and both calls will use the new value.
