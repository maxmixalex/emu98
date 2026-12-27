# Grammar and limits

Lowercase names denote grammar elements. Brackets indicate optional parts, braces allow zero or more repetitions and a vertical bar separates alternatives. Omit these notation marks when writing code. A final line break (nl) is optional.

```text
file      = { statement | sub }
sub       = SUB name nl block END SUB nl
block     = { statement }
statement = TAP key nl
          | HOLD key { , key } FOR duration nl
          | WAIT duration nl
          | STOP nl
          | CALL name nl
          | IF condition THEN nl block END IF nl
          | SELECT CASE Calc.Rom.Series nl
            branch { branch } END SELECT nl
branch    = CASE series nl block
condition = test { AND test }
test      = Calc.IsOn | Calc.Rom.Series <> series
series    = "G" | "GII" | "GIII"
duration  = digits ms | digits [ . fraction ] s
```

`digits` is a nonempty sequence of decimal digits. `fraction` has one to three digits. Attach the unit directly to the number. See [identifiers](macro-01-source.en.md) and [keys](macro-02-keys.en.md).

## Limits

| Resource | Maximum |
| --- | --- |
| File | 1 MiB, 65,536 lines |
| Line | 2,048 UTF-16 code units |
| Block nesting | 8 levels including CASE |
| Calls | 16 levels |
| Delay or hold | 600 seconds |
| Recorder or preview | 4,096 key events or preview actions |
| Between actions | Playback stops on reaching 131,072 processed lines. |

[Contents](macro.en.md)　[‹ Recording and diagnostics](macro-06-playback.en.md)
