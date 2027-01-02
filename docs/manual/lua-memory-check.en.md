# Check two memory access widths

One 16-bit read and two 8-bit reads at the same location let you check the byte order. This example uses the program counter to locate an instruction. Pause an executing program and verify that its address is in readable program memory.

## Read an instruction word

```lua
local addr = calc.cpu.pc
assert(addr % 2 == 0, "unaligned PC")
local mem = calc.memory
local first = mem.read8(addr)
local second = mem.read8(addr + 1)
local word = mem.read16(addr)
print(string.format("%08X: %04X", addr, word))
if mem.byteOrder == "little" then first, second = second, first end
assert(word == ((first << 8) | second))
```

No emulation advances between these reads. On a big-endian machine the byte at the lower address supplies the top eight bits of the instruction. For example, bytes `0xE0` and `0x03` form the word `0xE003`. Do not apply this check indiscriminately to peripherals. Their registers can require specific access widths.
