# 4. Conditional statements

```text
if_stmt     ::= "IF" condition "THEN" nl suite "END IF" nl
condition   ::= test ("AND" test)*
test        ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl case+ "END SELECT" nl
case        ::= "CASE" series nl suite
series      ::= '"G"' | '"GII"' | '"GIII"'
```

## Read-only properties

| Name | Value and evaluation |
| --- | --- |
| `Calc.IsOn` | True if the machine is awake when IF executes. It does not indicate menu readiness. |
| `Calc.Rom.Series` | The ROM reports `"G"`, `"GII"` or `"GIII"`. SH3 and SH4 GII models share the same value. A skin change has no effect. |

## IF

```text
IF test [AND test …] THEN
    statements
END IF
```

A `test` is either `Calc.IsOn` or `Calc.Rom.Series <> "series"`. Execute the body only if all tests hold. Otherwise continue after END IF. Separate AND with whitespace. ELSE, OR and general expressions are unavailable.

```basic
IF Calc.Rom.Series <> "GII" AND Calc.Rom.Series <> "GIII" THEN
    STOP
END IF
IF Calc.IsOn THEN
    TAP MENU
END IF
```

The first condition stops on a series outside the supported set. The second reads power state when that line executes.

## SELECT CASE

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 5
    CASE "GIII"
        TAP F1
END SELECT
TAP EXIT
```

Read the series once. Each CASE takes one double-quoted series name. Run only the matching branch and continue after END SELECT. A missing match also resumes there.

| Series | Keys sent |
| --- | --- |
| `G` | `EXIT` |
| `GII` | `5` → `EXIT` |
| `GIII` | `F1` → `EXIT` |

**Errors**　At least one CASE is required. Duplicate series, commands before the first CASE, CASE ELSE and model names in place of a series invalidate the file.

## Series selection

A SELECT without a matching CASE continues after END SELECT. Execution never falls through into the next case. The comparison in an IF is inequality. To select just one series, use a single CASE.

```basic
SELECT CASE Calc.Rom.Series
    CASE "GIII"
        IF Calc.IsOn THEN
            TAP MENU
        END IF
END SELECT
```

[Table of contents](macro.en.md)　[‹ Time and delays](macro-03-time.en.md)　[Procedure definitions and calls ›](macro-05-calls.en.md)
