# 计算器状态

## calc.isOn

只读布尔值，表示当前计算器是否开机。开机不保证已完成启动。需要操作某个菜单时，还应检查相应画面。

## calc.rom.series

只读字符串，取值为 `"G"`、`"GII"` 或 `"GIII"`。它由会话的硬件配置决定。早期 G 系列和 Slim 返回 `"G"`，SH3 和 SH4A 的 GII 机型以及 fx-FD10 Pro 返回 `"GII"`，GIII 系列返回 `"GIII"`。换用另一种皮肤不会改变该值。

```lua
if calc.isOn then
    print(calc.rom.series)
end
```

## calc.cpu

寄存器按名称访问，读取得到整数。将一个字段赋给局部变量可以保存该时刻的值。保留 `calc.cpu` 本身则仍能读取后续的状态。

| 只读字段 | 含义 |
| --- | --- |
| `r0` - `r15` | 当前通用寄存器 |
| `pc`, `pr` | 程序计数器和过程寄存器 |
| `sr`, `ssr` | 状态寄存器和保存的状态寄存器 |
| `spc` | 异常入口保存的程序计数器 |
| `gbr`, `vbr` | 全局基址和向量基址 |
| `mach`, `macl` | 乘累加寄存器的高位和低位 |

```lua
local r0 = calc.cpu.r0
run(1000)
print(r0, calc.cpu.r0)
```

## calc.model 和 calc.rom.version

`calc.model` 是当前仿真配置的字符串标识。不同外壳的计算器可能共用一个配置。`calc.rom.version` 是加载 ROM 时识别出的系统版本字符串，无法识别时为空字符串。版本文字可能含前导零，比较版本号时应逐段转换为数值。若只是要判断某个键能否使用，请查询 `calc.keyboard.hasKey`。

## calc.cpu.architecture、model 和 frequency

`calc.cpu.architecture` 标识指令集，当前取值为 `"sh3"` 或 `"sh4a"`。`calc.cpu.model` 提供处理器型号说明。`calc.cpu.frequency` 是仿真一秒对应的整数周期数。调快桌面仿真速度只会改变同一段客体时间在电脑上运行多久。

## calc.cpu.registers 和 calc.cpu.register

`calc.cpu.registers()` 返回当前架构支持的寄存器名称数组。`calc.cpu.register(name)` 按名称返回当前无符号寄存器值，名称未知时引发错误。前文中的 `calc.cpu.r0` 等字段适合固定架构的脚本。编写寄存器查看器时，可以直接遍历下列结果。每次读取都观察当前值，要与另一个时刻比较，须保存这些数值。

```lua
print(calc.model, calc.rom.version, calc.cpu.architecture)
local cpu = calc.cpu
for _, name in ipairs(cpu.registers()) do
    print(name, string.format("%08X", cpu.register(name)))
end
```
