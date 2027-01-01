# Calculator state

## calc.isOn

Read-only boolean indicating whether the calculator is on. A powered machine may still be starting. Before interacting with a menu, also check for the relevant screen.

## calc.rom.series

Read-only string, one of `"G"`, `"GII"` or `"GIII"`. This property describes the ROM of the selected session. Changing the skin does not change the value.

```lua
if calc.isOn then
    print(calc.rom.series)
end
```

## calc.cpu

Register fields return integers. Assign an individual field to a local variable to keep a value at a particular instant. Retaining `calc.cpu` itself lets the script read later states.

| Read-only fields | Meaning |
| --- | --- |
| `r0` - `r15` | Current general-purpose registers |
| `pc`, `pr` | Program counter and procedure register |
| `sr`, `ssr` | Status and saved status registers |
| `spc` | Saved program counter on exception entry |
| `gbr`, `vbr` | Global and vector base registers |
| `mach`, `macl` | High and low multiply-accumulate registers |

```lua
local r0 = calc.cpu.r0
run(1000)
print(r0, calc.cpu.r0)
```
