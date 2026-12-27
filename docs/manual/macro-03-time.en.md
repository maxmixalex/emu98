# WAIT and timing

**WAIT** `duration` delays the next operation. Previously queued taps can still complete. The **FOR** argument of **HOLD** uses the same notation.

| Parameter | Minimum | Maximum |
| --- | --- | --- |
| `WAIT` | `0ms` | `600s` |
| `HOLD … FOR` | `1ms` | `600s` |

**ms** takes a decimal integer. **s** takes a number with up to three fractional digits. Omit spaces between the number and its unit. Negative numbers and exponents are invalid. These forms are equivalent.

```basic
WAIT 2450ms
WAIT 2.45s
```

## Choosing a delay

Delays use the emulated clock. At twice normal speed the same delay takes about half the wall time. Pausing emulation ends playback.

Menu changes and power transitions take time. Digits can be tapped in succession. If a subsequent step depends on the display, wait after the transition before reading [Calc.IsOn](macro-04-branches.en.md).

[Contents](macro.en.md)　[‹ TAP, HOLD and key names](macro-02-keys.en.md)　[Conditions and families ›](macro-04-branches.en.md)
