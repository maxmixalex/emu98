# Emulation and output

## emu.cycles

Read-only integer giving the emulated cycle count of the chosen session. It includes cycles before the script started. Do not measure elapsed cycles across a restart.

## emu.isolated

Read-only boolean. This is `true` in an isolated session and `false` in the current session. Scripts can inspect this property. The caller selects the target.

## emu.restart

`emu.restart()`

Cold-start the selected calculator, preserving virtual flash and discarding RAM contents. Returns no values. Use `run` or `wait` afterwards to advance the boot sequence.

```lua
assert(emu.isolated, "use an isolated session")
emu.restart()
wait(duration.s(1))
print(calc.isOn, calc.cpu.pc)
```

## print

`print(...)`

Write the arguments to the script console, independently of the calculator text display. Values are separated by tabs and each call ends with a newline. The default output budget is 64 KiB per run. Exceeding it raises an error. Use `string.format` to control numeric formatting.

```lua
print(string.format("PC=%08X", calc.cpu.pc))
```

## message

`message(text [, title])`

Display plain text and wait for acknowledgement. Returns no values. The message must contain 1 to 4096 bytes and the optional title at most 256 bytes. Embedded NULs and out-of-range lengths raise errors. Count bytes after UTF-8 encoding. The CLI and Python SDK append the body to script output.

## confirm

`confirm(text [, title])`

Accept the same arguments as `message`. Only an explicit Yes returns `true`. No, closing the dialog and noninteractive execution return `false`. The prompt consumes no simulated cycles. Stopping execution interrupts the wait. Ask before the first modifying action so that declining leaves the calculator unchanged.

```lua
if not emu.isolated and not confirm("Clear input?", "RUN-MAT") then
    return
end
tap "AC/ON"
message("AC/ON")
```
