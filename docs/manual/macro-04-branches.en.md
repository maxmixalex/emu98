# Conditions and families

## Read-only properties

| Property | Type and value |
| --- | --- |
| **Calc.IsOn** | Boolean. True when the display is on and the processor is outside deep standby. |
| **Calc.Rom.Series** | String. The ROM family gives `"G"`, `"GII"` or `"GIII"`. |

Omit parentheses. The original fx-9860G reports `"G"`. Both SH3 and SH4 GII models report `"GII"`. Changing the skin leaves the family unchanged.

## IF and AND

**IF** reads the state on reaching the line. Use `Calc.IsOn` or `Calc.Rom.Series <> "series"`. Combine tests with **AND**. Every test must hold to enter the block. Put **THEN** at the end of the line and **END IF** on its own line.

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

## SELECT CASE

**SELECT CASE** reads the family once and runs the matching **CASE**. Execution resumes after **END SELECT**. Include at least one branch. Give each branch one distinct family. If none matches, the block does nothing.

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 5
    CASE "GIII"
        TAP F1
END SELECT
```

[Contents](macro.en.md)　[‹ WAIT and timing](macro-03-time.en.md)　[Procedures and termination ›](macro-05-calls.en.md)
