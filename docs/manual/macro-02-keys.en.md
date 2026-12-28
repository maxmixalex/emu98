# 2. Key events

```text
tap_stmt  ::= "TAP" key
hold_stmt ::= "HOLD" key ("," key)* "FOR" duration
```

## TAP

`TAP key`

Queue one press of a single key. The player releases it automatically. A tap specifies no duration. Use [HOLD](macro-02-keys.en.md#hold) when the firmware must detect a long press.

Two taps press a prefix and then a function key. Compare the key states in these two sequences.

```basic
TAP SHIFT
TAP MENU
```

## HOLD

`HOLD key [, key …] FOR duration`

Press the listed keys at the same time and release them together. The required `FOR` clause sets the duration from 1 ms to 600 s. The list does not encode an order of presses.

```basic
HOLD SHIFT, MENU FOR 0.3s
```

**Separator**　A comma separates keys. `TAP ,` presses the comma key. In `HOLD SHIFT, , FOR 200ms` the first comma separates keys and the second names a key.

**Errors**　Repeated keys, unknown names, a trailing separator or a [duration](macro-03-time.en.md#wait) outside the range fail validation before the first press.

## Key names

Use calculator key names. Changing host shortcuts does not change these names.

| Layout | Names |
| --- | --- |
| All | `F1` through `F6`, `0` through `9`, `SHIFT OPTN MENU AC/ON ALPHA EXIT DEL` |
| All | `UP DOWN LEFT RIGHT + - * / . , SQUARE EXE` |
| Standard and Slim | `VARS XTT LOG LN SIN COS TAN FRAC FD ( ) STORE ^ EXP NEG` |
| fx-FD10 Pro | `PROG DMS ANS SIDE_UP SIDE_DOWN SIDE_EXE` |

`XTT` enters a variable, `FD` switches between fractions and decimals, `NEG` enters a negative sign and `-` subtracts. `AC/ON` names one key.

## Key state transitions

A tap submits one complete keystroke. A hold makes all listed keys down for the same interval. After the interval the entire chord is released. Replacing a chord with several taps changes which combinations the keyboard scan can observe.

[Table of contents](macro.en.md)　[‹ Lexical analysis](macro-01-source.en.md)　[Time and delays ›](macro-03-time.en.md)
