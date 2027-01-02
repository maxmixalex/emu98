# Memory access

Byte addresses range from 0 through `0xFFFFFFFF`. The integer functions follow `calc.memory.byteOrder`, either `"big"` or `"little"`. Reads inspect mapped storage without initiating a guest peripheral transaction. Writes check the entire range before modifying writable RAM. Unmapped addresses, address wrap and inadmissible writes raise errors.

> [!WARNING]
> Writing changes the running program. The write examples below assume that `addr` points at the start of a reserved writable buffer.

## calc.memory.read8

`calc.memory.read8(address)`

Read 1 byte at `address` and return an integer from 0 to `0xFF`.

```lua
print(calc.memory.read8(calc.cpu.pc))
```

## calc.memory.read16

`calc.memory.read16(address)`

Read 2 bytes at `address` and return an integer from 0 to `0xFFFF`.

```lua
print(calc.memory.read16(calc.cpu.pc))
```

## calc.memory.read32

`calc.memory.read32(address)`

Read 4 bytes at `address` and return an integer from 0 to `0xFFFFFFFF`.

```lua
print(calc.memory.read32(calc.cpu.pc))
```

## calc.memory.write8

`calc.memory.write8(address, value)`

Write 1 byte starting at `address` and return no values. An integer `value` outside 0 to `0xFF` raises an error.

`calc.memory.write8(addr, 0x12)`

## calc.memory.write16

`calc.memory.write16(address, value)`

Write 2 bytes starting at `address` and return no values. An integer `value` outside 0 to `0xFFFF` raises an error.

`calc.memory.write16(addr, 0x1234)`

## calc.memory.write32

`calc.memory.write32(address, value)`

Write 4 bytes starting at `address` and return no values. An integer `value` outside 0 to `0xFFFFFFFF` raises an error.

`calc.memory.write32(addr, 0x12345678)`

## calc.memory.read

`calc.memory.read(address, count)`

Return a binary string in increasing address order. Supply an integer count of 1 to 4096 bytes. The string can include zero bytes and `#data` equals the requested size. With the program counter in readable instruction memory, compare its first two bytes with one 16-bit read.

```lua
local mem, pc = calc.memory, calc.cpu.pc
local bytes = mem.read(pc, 2)
local fmt = mem.byteOrder == "big" and ">I2" or "<I2"
assert(#bytes == 2 and string.unpack(fmt, bytes) == mem.read16(pc))
```

## calc.memory.write

`calc.memory.write(address, data)`

Write a binary string of 1 to 4096 bytes in order, starting at `address`. No byte swapping occurs. Returns no values. To write a sequence of integers, use `string.pack` with explicit widths and byte order. Save the original bytes if they will be needed later. Writes to the current session survive script exit.
