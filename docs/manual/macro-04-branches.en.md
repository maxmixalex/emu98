# 3. Conditions and branches

## Calculator properties

`Calc.IsOn` is true when the display is enabled and the calculator is outside deep standby. `Calc.Rom.Series` identifies the ROM series. The original fx-9860G and [[model:fx-9860G Slim]] both belong to `"G"`. SH3 and SH4 GII models both belong to `"GII"`. A series can include several keyboard layouts.

Playback reads the current calculator. Tests read the state of the isolated copy at the point of evaluation. A later check can observe a different power state.

## IF

```text
if_stmt   ::= "IF" condition "THEN" nl suite "END IF" nl
condition ::= test ("AND" test)*
test      ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
```

`THEN` ends the condition line. If every test succeeds the suite executes. Otherwise execution resumes after `END IF`. The operator `<>` means unequal.

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

## SELECT CASE

```text
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl case+ "END SELECT" nl
case        ::= "CASE" series nl suite
```

The series is read once. Only the matching branch runs, then control passes beyond `END SELECT`. At least one `CASE` is required. Each series may appear once. An unlisted series skips the selection entirely.

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 2
    CASE "GIII"
        TAP 3
END SELECT
TAP 0
```

Starting with an empty line, a GII enters 20, a GIII enters 30 and a first-generation model enters only 0.
