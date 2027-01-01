# Memory access

An address is an integer from 0 to `0xFFFFFFFF` denoting a byte address in the emulated calculator. Multi-byte values use big-endian order. These functions use the debugger's array access interface. Writes require writable RAM. Reads use mapped array memory. A failed access raises an error.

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
