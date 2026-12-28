# 3. Time and delays

```text
wait_stmt ::= "WAIT" duration
duration  ::= digits "ms" | digits ["." fraction] "s"
digits    ::= digit+
fraction  ::= digit [digit [digit]]
```

## WAIT

`WAIT duration`

Delay new input. Queued taps can still complete. Durations use the emulated clock. Pausing emulation pauses the timer.

| Parameter | Unit and format | Range |
| --- | --- | --- |
| `WAIT` | Whole milliseconds or seconds | 0 to 600,000 ms |
| [HOLD](macro-02-keys.en.md#hold) | Same format | 1 to 600,000 ms |

## Duration literals

Seconds allow up to three fractional digits. Include a digit before the decimal point. Attach the unit directly. `WAIT 0ms` does not wait for the display to become ready.

| Input | Result |
| --- | --- |
| `2.45s`　`2450ms` | Both specify 2,450 ms |
| `.5s`　`5 ms`　`1e3ms` | Invalid forms. Use `0.5s`, `5ms` and `1s` |
| `0.0004s` | Too many digits. Rejected without rounding |

## Execution order

```basic
HOLD RIGHT FOR 300ms
WAIT 0.2s
TAP EXE
```

Relative to the start of RIGHT, release it at 300 ms and queue EXE at 500 ms. If the next menu is still opening, increase the delay after the instruction that opens it.

[Table of contents](macro.en.md)　[‹ Key events](macro-02-keys.en.md)　[Conditional statements ›](macro-04-branches.en.md)
