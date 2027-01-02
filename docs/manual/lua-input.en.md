# Input and timing

The six functions below act on the selected calculator and return no values. Lua permits a single literal string or table constructor to stand alone as an argument, so `tap "EXE"` and `tap("EXE")` are equivalent. See [Keyboard](lua-keyboard.en.md) for key names and timing.

## tap

`tap(key)`

Send a complete contact and advance through both the pressed and released scans for the selected machine. The key has been released on return, although the application may still be drawing. On machines with alphabetic input, an uppercase letter can represent an ALPHA sequence, costing two taps. An unknown key raises an error.

## hold

`hold(key, interval)` or `hold(keys, interval)`

Pass one physical key or a dense, one-based sequence of 1 to 64 distinct physical keys. Contacts start at the same virtual instant and end in reverse order after the given Duration. There is no extra release delay. A very short contact may fall between scans. If a key is invalid or already pressed, or if the wait fails, the function releases the contacts it established.

```lua
local ms = duration.ms
hold({"SHIFT", "LEFT"}, ms(200))
wait(ms(100))
```

## press

`press(key)`

Close a physical contact without advancing time. The key stays pressed until released, restarted or cleaned up on script exit. Pressing it twice raises an error. To stagger two contacts, advance time between them.

```lua
local ms = duration.ms
press "SHIFT"
wait(ms(100))
press "LEFT"
wait(ms(100))
release "LEFT"
release "SHIFT"
```

## release

`release(key)`

Release a physical key held by this script. No time passes. A missing matching press raises an error. To produce repeated input, allow a scan between contacts or use `tap`.

## wait

`wait(interval)`

Advance by a [Duration](lua-duration.en.md). Fractions of a cycle carry into later timed operations. A zero interval advances nothing. Elapsed time belongs to the simulated calculator. Wall time depends on host performance.

## run

`run(cycles)`

Request an integer between zero and `2^63-1` cycles within the remaining budget. Execution returns at an instruction boundary and may slightly exceed the requested count. Measure the actual interval with `emu.cycles`. If a breakpoint interrupts the advance, the call raises an error after the instructions already executed.

```lua
local start = emu.cycles
run(1000)
assert(emu.cycles - start >= 1000)
```
