# Checking a program’s output

## Choosing starting and observation points

Suppose a program reads the keyboard, increments a counter for [[key:EXE]] and stores the low byte at `88001000`. Stop the program while it is waiting for input, verify that the counter is zero and save the state. Use the same starting state for the automated test.

```basic
ASSERT MEM 88001000 = 00
CALL Confirm
ASSERT MEM 88001000 = 01
CALL Confirm
ASSERT MEM 88001000 = 02

SUB Confirm
    TAP EXE
    WAIT 100ms
END SUB
```

## Interpreting the failing line

If the first line fails, check the starting state and address. On failure at line three, check whether the application accepts the confirmation key and has had time to respond. If only line five fails, check whether it detected the release before accepting another press.

To inspect the counter before release, replace `TAP EXE` with `DOWN EXE`, a `RUN` interval, an assertion and `UP EXE`. This distinguishes writes made while the key is pressed from writes made after its release.
