# 仿真与输出

## emu.cycles

只读整数，当前会话的仿真周期计数。读数包含脚本开始之前经过的周期。比较相邻两次读数时，不应跨越重新启动。

## emu.isolated

只读布尔值。隔离会话为 `true`，当前会话为 `false`。脚本可以检查该值，运行目标由调用方指定。

## emu.restart

`emu.restart()`

冷启动所选计算器，保留虚拟闪存，丢弃 RAM 内容。函数没有返回值。要观察开机过程，调用后用 `run` 或 `wait` 推进仿真。

```lua
assert(emu.isolated, "use an isolated session")
emu.restart()
wait "1s"
print(calc.isOn, calc.cpu.pc)
```

## print

`print(...)`

把传入的值输出到脚本控制台。输出和计算器的文本屏幕相互独立。一个脚本的输出额度为 64 KiB。需要特定数字格式时用 `string.format`。

```lua
print(string.format("PC=%08X", calc.cpu.pc))
```
