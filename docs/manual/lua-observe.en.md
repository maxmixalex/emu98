# 2. From observation to an assertion

A script sees a bitmap of the screen. For a display test, first decide whether to check that the display changed or that it matches a known good image exactly.

## Compare two instants

Run this on an ordinary calculation line in RUN-MAT. Clear the input line and let the display settle before recording the first image.

```lua
tap "AC/ON"
wait(duration.ms(400))
local blank = calc.screen.hash()
tap "8"
wait(duration.ms(400))
local entered = calc.screen.hash()
assert(entered ~= blank, "display unchanged")
print(blank, entered)
```

`local` retains the result at the first observation. The second call to `hash()` samples the new image. Equal digests cause `assert` to stop the script at the failing line. Different digests establish only that some pixel changed. Even a blinking cursor can change the digest.

## Choose an isolated session

Select an isolated session and run the script again. The new session starts from the current state. Input and waits affect the copy. Read the result in the script output. For repeatable tests, restore a saved starting state before each run.

```lua
assert(emu.isolated, "select an isolated session")
local start = emu.cycles
run(1000)
local elapsed = emu.cycles - start
assert(elapsed >= 1000, "execution stopped early")
print(elapsed, calc.cpu.pc)
```

The first assertion checks the selected target before any emulation is advanced. The last line prints the actual cycle count and the program counter after execution. Its value depends on the program running at the start.
