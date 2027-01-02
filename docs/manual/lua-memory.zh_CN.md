# 内存访问

地址按字节计，取值从 0 到 `0xFFFFFFFF`。`calc.memory.byteOrder` 为 `"big"` 或 `"little"`，指定读写整数的字节序。读操作观察映射的存储内容，不触发客体外设的读操作。写操作只接受可写 RAM，整个区间通过检查后才开始修改。地址越界、跨越地址空间末端或目标不可访问会引发错误。

> [!WARNING]
> 修改内存会影响正在运行的程序。下列写入示例仅适用于已预留的可写缓冲区，`addr` 指向其首字节。

## calc.memory.read8

`calc.memory.read8(address)`

从 `address` 开始读 1 个字节。返回 0 到 `0xFF` 的整数。

```lua
print(calc.memory.read8(calc.cpu.pc))
```

## calc.memory.read16

`calc.memory.read16(address)`

从 `address` 开始读 2 个字节。返回 0 到 `0xFFFF` 的整数。

```lua
print(calc.memory.read16(calc.cpu.pc))
```

## calc.memory.read32

`calc.memory.read32(address)`

从 `address` 开始读 4 个字节。返回 0 到 `0xFFFFFFFF` 的整数。

```lua
print(calc.memory.read32(calc.cpu.pc))
```

## calc.memory.write8

`calc.memory.write8(address, value)`

从 `address` 开始写 1 个字节，无返回值。`value` 必须是 0 到 `0xFF` 的整数，超出范围时引发错误。

`calc.memory.write8(addr, 0x12)`

## calc.memory.write16

`calc.memory.write16(address, value)`

从 `address` 开始写 2 个字节，无返回值。`value` 必须是 0 到 `0xFFFF` 的整数，超出范围时引发错误。

`calc.memory.write16(addr, 0x1234)`

## calc.memory.write32

`calc.memory.write32(address, value)`

从 `address` 开始写 4 个字节，无返回值。`value` 必须是 0 到 `0xFFFFFFFF` 的整数，超出范围时引发错误。

`calc.memory.write32(addr, 0x12345678)`

## calc.memory.read

`calc.memory.read(address, count)`

返回从低地址到高地址排列的二进制字符串。长度 `count` 为 1 到 4096 的整数。字符串可以包含零字节，`#data` 始终等于请求的长度。下例按目标机器的字节序解释前两个字节，并与一次 16 位读取核对。执行前请确认程序计数器指向可读取的指令存储区。

```lua
local mem, pc = calc.memory, calc.cpu.pc
local bytes = mem.read(pc, 2)
local fmt = mem.byteOrder == "big" and ">I2" or "<I2"
assert(#bytes == 2 and string.unpack(fmt, bytes) == mem.read16(pc))
```

## calc.memory.write

`calc.memory.write(address, data)`

将二进制字符串的第一个字节写到 `address`，随后逐字节递增地址。长度须为 1 到 4096 字节。函数不转换字节序，没有返回值。要写入一组整数，可用 `string.pack` 明确指定宽度和字节序。若需恢复原值，写入前应保存同一区间的副本。脚本退出不会撤销在当前会话里的写入。
