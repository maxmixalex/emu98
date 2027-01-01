# Input and timing

Key names are strings. For example, `"AC/ON"` denotes [[key:AC/ON]] and `"F1"` denotes [[key:F1]]. Invalid arguments raise Lua errors. The operations on this page return no values.

## tap

`tap(key)`

Press and release one key, advancing emulation to let the keyboard scanner observe it. An ordinary tap takes six scan periods, approximately 182 milliseconds. A single uppercase letter takes twelve periods. A subsequent `wait` adds time to that interval. Consecutive calls enter separate keystrokes.

```lua
tap "1"
tap "0"
```

## hold

`hold(key, duration)` or `hold(keys, duration)`

Press a key or a group of keys for the given duration and release them. The `keys` argument is an array of 1 to 64 names indexed consecutively from 1. The effect of a chord depends on the current calculator mode.

```lua
hold("RIGHT", "500ms")
hold({"SHIFT", "LEFT"}, "200ms")
```

## down

`down(key)`

Press a key and leave it down. Pressing the same held key again raises an error. Use `wait` to control the duration and `up` to release individual keys. The following keys overlap for 100 milliseconds.

```lua
down "SHIFT"
wait(100)
down "LEFT"
wait(100)
up "LEFT"
up "SHIFT"
```

## up

`up(key)`

Release a key held by the script. Releasing a key the script does not hold raises an error. This does not generate another tap. To let the calculator register the release before the next press, wait for a scan interval after calling it.

```lua
down "RIGHT"
wait "300ms"
up "RIGHT"
wait "100ms"
```

## wait

`wait(duration)`

Advance by a duration of emulated time. An integer denotes milliseconds. A string can contain whole milliseconds or seconds with up to three decimal places. The maximum interval is 600 seconds per call. `wait(1250)`, `wait "1250ms"` and `wait "1.25s"` are equivalent.

## run

`run(cycles)`

Advance the simulation by an integer cycle budget. Cycle counts differ from CPU instruction counts. To measure the actual advance, read `emu.cycles` before and after the call.

```lua
local t = emu.cycles
run(1000)
print(emu.cycles - t)
```
