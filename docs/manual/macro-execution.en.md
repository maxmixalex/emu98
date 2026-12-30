# Cycle counts and individual key events

## RUN

`RUN cycles` advances the isolated copy in CPU cycles. The count is a decimal integer from 1 through 200000000. The relation between cycle count and instruction count depends on the instructions executed.

```basic
RUN 1000
ASSERT REG R2 = 00000003
```

The example checks R2 after advancing 1000 cycles from the initial state. To inspect a location before and after a key event, place assertions on both sides of it.

## DOWN and UP

`DOWN key` sets the pressed state of a key. `UP key` releases it. Each affects one key. A test can advance time or examine state between them.

```basic
DOWN SHIFT
RUN 1000
ASSERT MEM 88000000 = 01
UP SHIFT
RUN 1000
ASSERT MEM 88000000 = 00
```

This assumes a program that stores the shift key state at `88000000`. Substitute the program’s actual status byte and adjust `RUN` to its scanning interval. For the down arrow use `TAP DOWN`, or `DOWN DOWN` and `UP DOWN` in a test.
