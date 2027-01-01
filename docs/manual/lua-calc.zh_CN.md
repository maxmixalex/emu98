# 计算器状态

## calc.isOn

只读布尔值，表示当前计算器是否开机。开机不保证已完成启动。需要操作某个菜单时，还应检查相应画面。

## calc.rom.series

只读字符串，取值为 `"G"`、`"GII"` 或 `"GIII"`。它来自选定会话的 ROM。换用另一种皮肤不会改变该值。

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
