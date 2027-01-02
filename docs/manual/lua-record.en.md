# Recording and editing keystrokes

## Record a calculation

Clear the input line in RUN-MAT. Start recording, press [[key:6]], [[key:+]], [[key:7]] and [[key:EXE]], and stop when 13 appears. Save the script and inspect its source in the manager.

Use `tap` for a brief press and `hold` for a sustained press. For overlapping keys pressed or released at different instants, use separate `press` and `release` calls. When removing pauses spent deciding what to press, keep the waits the firmware needs to open a menu, redraw or finish a calculation.

## Repeat from a fixed state

Return to the blank input line used for recording and run the example below. The initial clear also lets the script start with digits already present on the line.

```lua
tap "AC/ON"
tap "6"
tap "+"
tap "7"
tap "EXE"
wait(duration.ms(500))
print(calc.screen.hash())
```

The recorder observes input. It has no information about the expected image at the end of a wait. For a regression test, add a [result check](lua-display.en.md).
