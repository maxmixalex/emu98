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
wait "1s"
print(calc.isOn, calc.cpu.pc)
```

## print

`print(...)`

Write the arguments to the script console, independently of the calculator text display. The output budget is 64 KiB per run. Use `string.format` to control numeric formatting.

```lua
print(string.format("PC=%08X", calc.cpu.pc))
```
