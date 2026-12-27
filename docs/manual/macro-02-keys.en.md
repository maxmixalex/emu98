# TAP, HOLD and key names

| Syntax | Effect |
| --- | --- |
| **TAP** `key` | Queue one key press followed by its release. |
| **HOLD** `key[, key…] FOR duration` | Press all listed keys together and release them after the interval. |

Names refer to physical calculator keys, independent of computer shortcuts. Separate keys with commas and specify each key once. For time units, see [WAIT](macro-03-time.en.md).

```basic
TAP MENU
WAIT 500ms
HOLD RIGHT FOR 300ms
```

A comma can itself be a key. Write `TAP ,` for a single tap. In `HOLD SHIFT, , FOR 200ms`, the first comma separates keys and the second is the comma key.

## Key names

| Layout | Accepted names |
| --- | --- |
| All | `F1` through `F6`, `0` through `9`, `SHIFT OPTN MENU AC/ON ALPHA EXIT DEL` |
| All | `UP DOWN LEFT RIGHT + - * / . , SQUARE EXE` |
| Standard and Slim | `VARS XTT LOG LN SIN COS TAN FRAC FD ( ) STORE ^ EXP NEG` |
| fx-FD10 Pro | `PROG DMS ANS SIDE_UP SIDE_DOWN SIDE_EXE` |

`XTT` selects the variable key. `FD` converts fractions and decimals. Use `NEG` for a negative sign and `-` for subtraction. `AC/ON` is a single key.

[Contents](macro.en.md)　[‹ Files and tokens](macro-01-source.en.md)　[WAIT and timing ›](macro-03-time.en.md)
