# 内存访问

地址是 0 到 `0xFFFFFFFF` 的整数，表示模拟计算器中的字节地址。多字节值按大端序排列。下列函数使用调试器的数组访问接口。写入目标限于可写 RAM。读取只访问映射的数组存储区。访问失败会引发错误。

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
