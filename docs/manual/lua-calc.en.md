# Calculator state

## calc.isOn

Read-only boolean indicating whether the calculator is on. A powered machine may still be starting. Before interacting with a menu, also check for the relevant screen.

## calc.rom.series

Read-only string, one of `"G"`, `"GII"` or `"GIII"`. The hardware profile determines the series. Early G and Slim models report `"G"`. Both SH3 and SH4A GII models and the fx-FD10 Pro report `"GII"`. GIII models report `"GIII"`. Changing the skin does not change the value.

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

## calc.model and calc.rom.version

`calc.model` identifies the selected machine profile. Several retail models may share a profile. `calc.rom.version` is the OS version string identified at load time or an empty string when unknown. Parse numeric components before comparing versions. For key availability prefer `calc.keyboard.hasKey`.

## calc.cpu.architecture, model and frequency

`calc.cpu.architecture` identifies the instruction set, currently `"sh3"` or `"sh4a"`. `calc.cpu.model` describes the processor. The integer `calc.cpu.frequency` gives the model cycles in one simulated second. Changing the desktop speed affects elapsed host time.

## calc.cpu.registers and calc.cpu.register

`calc.cpu.registers()` returns the register names for this architecture. `calc.cpu.register(name)` reads an unsigned register value and raises an error on unknown names. Fields such as `calc.cpu.r0` are convenient for scripts targeting a specific architecture. Enumerate names for a portable viewer. To compare two moments, save the numbers returned by the first set of reads.

```lua
print(calc.model, calc.rom.version, calc.cpu.architecture)
local cpu = calc.cpu
for _, name in ipairs(cpu.registers()) do
    print(name, string.format("%08X", cpu.register(name)))
end
```
