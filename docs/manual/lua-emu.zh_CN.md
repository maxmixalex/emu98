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
wait(duration.s(1))
print(calc.isOn, calc.cpu.pc)
```

## print

`print(...)`

把传入的值输出到脚本控制台。输出和计算器的文本屏幕相互独立。相邻参数之间写入一个制表符，末尾换行。一次执行的默认输出额度为 64 KiB，超出额度会引发错误。需要特定数字格式时用 `string.format`。

```lua
print(string.format("PC=%08X", calc.cpu.pc))
```

## message

`message(text [, title])`

显示纯文本消息。脚本等待确认，不返回值。`text` 为 1 到 4096 字节的字符串，标题可省略，最长 256 字节。二者均不得含零字节。长度按 UTF-8 编码后的字节数计算，超出范围会引发错误。命令行和 Python SDK 将消息正文写入脚本输出。

## confirm

`confirm(text [, title])`

参数与 `message` 相同。只有明确选择“是”时返回 `true`。选择“否”、关闭对话框或在没有交互界面的环境运行时返回 `false`。对话框不消耗仿真周期。停止执行会终止等待。将确认放在第一次改变状态的调用前，拒绝操作就不会留下部分修改。

```lua
if not emu.isolated and not confirm("Clear input?", "RUN-MAT") then
    return
end
tap "AC/ON"
message("AC/ON")
```
