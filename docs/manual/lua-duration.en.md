# Duration

A Duration represents a nonnegative interval. Use durations for keyboard scans and display delays. Use `run` with a cycle count to compare execution costs. The model clock relates the two quantities.

## duration.ns, us, ms, s and min

`duration.ns(n)`, `duration.us(n)`, `duration.ms(n)`, `duration.s(n)` and `duration.min(n)` construct intervals in nanoseconds, microseconds, milliseconds, seconds and minutes. Supply a finite nonnegative number. The result has a read-only integer field, `nanoseconds`. Its string representation is the decimal count followed by `ns`.

## Arithmetic and precision

Add, subtract and compare two durations. Multiply on either side by a finite nonnegative scalar. Divide a duration by a finite positive scalar. Operations produce new values and leave the operands unchanged. Adding a number to a duration or giving `wait` a string raises an error.

The range is zero to `2^63-1` nanoseconds. Integral construction and scaling use integer arithmetic. Floating inputs use double precision. Each operation rounds to the nearest nanosecond with halfway cases rounded up. Dividing one nanosecond by two and doubling the result therefore yields two nanoseconds. Division by zero, negative results and overflow raise errors.

```lua
local ms, s = duration.ms, duration.s
local interval = s(1) + ms(250)
assert(interval.nanoseconds == 1250000000)
assert(2 * interval == s(2.5))
assert(duration.ns(1) / 2 == duration.ns(1))
assert(not pcall(function() return ms(1) - s(1) end))
wait(interval / 5)
```

## Conversion to cycles

Within one execution, `wait` and `hold` share a fractional cycle remainder. An interval shorter than a cycle can thus contribute to the next timed operation. `run` and `tap` work directly in cycles. `emu.restart()` clears the remainder and leaves the consumed budget charged.
