# Keyboard input and waiting

## TAP

`TAP key` presses and releases one key. Taps are processed in source order, including repeated taps of the same key. To invoke the function above [[key:MENU]], tap [[key:SHIFT]] and then [[key:MENU]].

```basic
TAP SHIFT
TAP MENU
```

## HOLD

`HOLD key [, key …] FOR duration` presses the listed keys together and releases them at the end of the interval. Each key may occur once. Two separate holds have no overlap.

```basic
HOLD UP, RIGHT FOR 200ms
HOLD RIGHT FOR 100ms
```

A comma can also name a key. In `HOLD SHIFT, , FOR 100ms` the first comma separates two key names and the second names the comma key.

## WAIT

`WAIT duration` lets the calculator run while deferring the next instruction. The interval uses emulated time. Pausing suspends the wait and increasing emulation speed shortens the real time taken. `WAIT 0ms` adds no delay.

```basic
HOLD RIGHT FOR 300ms
WAIT 0.2s
TAP EXE
```

Here the 200-millisecond wait begins on releasing [[key:RIGHT]]. Preview times are 0, 300 and 500 respectively.

## Key names

| Keyboard | Available names |
| --- | --- |
| Digits and operators on all layouts | `0` through `9`, `.`, `,`, `+`, `-`, `*`, `/`, `SQUARE` |
| Functions on all layouts | `F1` through `F6`, `SHIFT`, `ALPHA`, `OPTN`, `MENU`, `AC/ON`, `EXIT`, `DEL`, `EXE` |
| Cursor keys on all layouts | `UP`, `DOWN`, `LEFT`, `RIGHT` |
| Standard layout and [[model:fx-9860G Slim]] | `VARS`, `XTT`, `LOG`, `LN`, `SIN`, `COS`, `TAN`, `FRAC`, `FD`, `(`, `)`, `STORE`, `^`, `EXP`, `NEG` |
| Additional keys on [[model:fx-9860G Slim]] | `HELP`, `LIGHT` |
| Additional keys on [[model:fx-FD10 Pro]] | `PROG`, `DMS`, `ANS`, `SIDE_UP`, `SIDE_DOWN`, `SIDE_EXE` |

On the standard layout `XTT` denotes the key marked X, θ, T. `FD` switches between fractional and decimal display. `STORE` denotes the assignment arrow. `NEG` enters a negative sign and `-` denotes subtraction. `AC/ON` is a single key name. `SIDE_EXE` and `EXE` identify separate contacts.

Emu98 checks the spelling of every key name when it parses the source. Availability depends on the calculator. For instance, `LIGHT` is a valid name, but only the Slim has this dedicated key. The [preview](macro-07-playback.en.md) reports unavailable keys along the selected path.
