# 核对两个读取宽度

用同一个地址做一次 16 位读取和两次 8 位读取，可以检查字节顺序。下面从程序计数器选择指令地址，所以应在正常执行程序的计算器上暂停，并确认该地址属于可读取的程序区。

## 读取指令字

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

程序在三次读取之间没有推进仿真。在大端机器上，低地址处的字节对应指令字的高八位。如果第一字节为 `0xE0`，第二字节为 `0x03`，合成的指令字就是 `0xE003`。请勿将这项检查照搬到外设寄存器。外设对访问宽度有各自的要求。
