# 按键和时间

所有按键名都用字符串表示。例如 `"AC/ON"` 对应 [[key:AC/ON]]，`"F1"` 对应 [[key:F1]]。参数不合法会引发 Lua 错误。下列操作函数没有返回值。

## tap

`tap(key)`

按下并松开一个键，推进仿真，使键盘扫描能读到这次操作。普通点按占用六个扫描周期，约 182 毫秒。单个大写字母的输入占用十二个扫描周期。点按结束后的 `wait` 另计。连续两次调用会依次操作两个键。

```lua
tap "1"
tap "0"
```

## hold

`hold(key, duration)` 或 `hold(keys, duration)`

在指定时长内按住一个键或一组键，到期松开。`keys` 是从下标 1 开始、连续存放 1 到 64 个键名的数组。使用组合键前要先确认当前模式所定义的功能。

```lua
hold("RIGHT", "500ms")
hold({"SHIFT", "LEFT"}, "200ms")
```

## down

`down(key)`

按下后保持。再次按下同一键会引发错误。用 `wait` 控制持续时间，用 `up` 单独松开。下例中两键共同按住 100 毫秒。

```lua
down "SHIFT"
wait(100)
down "LEFT"
wait(100)
up "LEFT"
up "SHIFT"
```

## up

`up(key)`

松开脚本按住的键。键未按住时会引发错误。此调用不包含一次新的点按。若需计算器在下一次按键前识别松开动作，可在调用后等待一段扫描时间。

```lua
down "RIGHT"
wait "300ms"
up "RIGHT"
wait "100ms"
```

## wait

`wait(duration)`

按仿真时间推进。整数以毫秒计，带单位的字符串使用整数毫秒或最多三位小数的秒数。单次最长 600 秒。`wait(1250)`、`wait "1250ms"` 和 `wait "1.25s"` 等价。

## run

`run(cycles)`

按指定的整数周期数推进仿真。周期数与执行的 CPU 指令数不同。要测量实际推进量，在调用前后读取 `emu.cycles`。

```lua
local t = emu.cycles
run(1000)
print(emu.cycles - t)
```
