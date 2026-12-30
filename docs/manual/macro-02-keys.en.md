# 2. Key statements

A key statement sends input to the calculator keyboard. `TAP` performs one complete keystroke. `HOLD` keeps one or more keys down for a specified interval. Both statements take the names of physical calculator keys. Changing a host keyboard shortcut leaves the macro unchanged.

```text
tap_stmt  ::= "TAP" key
hold_stmt ::= "HOLD" key ("," key)* "FOR" duration
```

## TAP

`TAP key`

Queue a single keystroke. Each statement takes exactly one key name. Emu98 processes the presses and releases in order, so it is possible to enter the same digit twice in succession.

On an empty line in RUN-MAT the following macro enters `11` and squares it.

```basic
TAP 1
TAP 1
TAP SQUARE
TAP EXE
```

A legend above a key often designates a function reached by a prefix key. To select the shifted function of [[key:MENU]], press and release [[key:SHIFT]], then press [[key:MENU]]. Write the two actions as separate statements.

```basic
TAP SHIFT
TAP MENU
```

## HOLD

`HOLD key [, key …] FOR duration`

Press all the named keys together and release them together at the end of the specified [interval](macro-03-time.en.md). The duration ranges from 1 millisecond to 600 seconds. When a cursor key is held down, the application running on the calculator determines whether the cursor repeats and how soon repetition starts.

```basic
HOLD RIGHT FOR 0.4s
```

When two keys must be down at the same time, list both in one `HOLD`. In this example the keyboard reports two direction keys together for 200 milliseconds. With two consecutive `HOLD` statements the first key would be released before the second was pressed.

```basic
HOLD UP, RIGHT FOR 200ms
```

A key may occur only once in a combination. The separator between keys is a comma. A comma in a position where the parser expects a key name denotes the comma key itself.

```basic
TAP ,
HOLD SHIFT, , FOR 200ms
```

On the second line the first comma separates the two names and the second names a key. `HOLD SHIFT, FOR 200ms` is missing the second key name.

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
