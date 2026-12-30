# 4. Conditional statements

A macro can follow several paths. `IF` decides whether to execute a group of statements. `SELECT CASE` chooses a group by ROM series. Conditional statements may be nested. The matching `END` line determines the extent of each block.

## Calculator properties

`Calc` provides two read-only properties. The player reads them when execution reaches a conditional statement. The preview uses the state at the time it was generated, as described in [Recording, preview and playback](macro-07-playback.en.md).

| Property | Meaning |
| --- | --- |
| `Calc.IsOn` | True while the LCD is enabled and the calculator is out of deep standby |
| `Calc.Rom.Series` | The current ROM series, one of `"G"`, `"GII"` or `"GIII"` |

The original fx-9860G and the [[model:fx-9860G Slim]] both belong to `"G"`. Both SH3 and SH4 versions of the GII belong to `"GII"`. Changing the skin or host keyboard shortcuts leaves this property unchanged. The series alone cannot distinguish the Slim from a portrait model in the same family.

`Calc.IsOn` describes the power state. It can be true while the calculator is drawing a graph, waiting for input or displaying the main menu. Use [`WAIT`](macro-03-time.en.md#wait) to allow time for an operation to finish.

## IF

```text
IF test [AND test …] THEN
    statements
END IF
```

If all tests are true, execute the statements following `THEN`. If any test is false, skip the entire block. Both paths resume after `END IF`. The keyword `THEN` must end the line containing the condition.

A test can be `Calc.IsOn` or a comparison using `<>` to check that the ROM belongs to a different series. Separate successive tests with `AND` surrounded by white space. This example opens the main menu when the calculator is on and the ROM belongs to a series other than the original G.

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

`IF` has no `ELSE` clause. It does not accept `=`, `OR` or general arithmetic expressions. To match one particular series, use a selection with a single `CASE`.

## SELECT CASE

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 2
    CASE "GIII"
        TAP 3
END SELECT
TAP 0
```

The player reads the series once on reaching `SELECT CASE`. If it finds a match, it executes that branch up to the next `CASE` or `END SELECT` and resumes after the selection. If there is no match, it skips all branches.

On a blank RUN-MAT line this example enters `20` on a GII, `30` on a GIII and just `0` on the original series. All three paths share the last statement.

Every selection needs at least one `CASE`. Each `CASE` takes a single series name in double quotes. A series can occur only once in a selection. There is no `CASE ELSE`. Only comments and empty lines may precede the first `CASE` inside a selection.

## Combining conditions and selections

Place a shared condition on the outside and the actions specific to each series inside the branches. This example enters a one-digit series number and presses [[key:EXE]] when the calculator is on. When it is off, the entire `IF` block is skipped, including the final tap.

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
    TAP EXE
END IF
```

Moving `TAP EXE` below `END IF` would queue the key regardless of the power state. Moving a closing statement changes which lines the condition controls. Reindenting them alone has no effect.
