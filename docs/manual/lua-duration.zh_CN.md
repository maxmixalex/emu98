# 时长 Duration

`Duration` 表示一段非负时间。键盘扫描和画面刷新适合用时长描述。若要比较同一段机器代码的执行成本，用 `run` 指定整数周期数。两个量的换算取决于目标机器的时钟频率。

## duration.ns、us、ms、s 和 min

`duration.ns(n)`、`duration.us(n)`、`duration.ms(n)`、`duration.s(n)` 和 `duration.min(n)` 分别按纳秒、微秒、毫秒、秒、分钟创建时长。`n` 必须是有限的非负数。构造结果具有只读整数字段 `nanoseconds`。`tostring` 使用十进制数和后缀 `ns`。

## 运算和精度

两个时长可以相加、相减，或用比较运算符比较。乘以一个非负数时，标量可以在任一侧。除法要求左侧为时长，右侧为严格正的标量。每次运算返回新的时长，原值保持不变。不能将裸数加到时长上，也不能将字符串直接传给 `wait`。

底层单位为纳秒，范围为 0 到 `2^63-1`。整数构造和整数缩放按整数计算。浮点输入按双精度计算。结果舍入到最近的纳秒，恰好半纳秒时向上取整。因此把 1 纳秒除以 2 再乘以 2，结果为 2 纳秒。分母为零、结果为负或超出范围时均引发错误。

```lua
local ms, s = duration.ms, duration.s
local interval = s(1) + ms(250)
assert(interval.nanoseconds == 1250000000)
assert(2 * interval == s(2.5))
assert(duration.ns(1) / 2 == duration.ns(1))
assert(not pcall(function() return ms(1) - s(1) end))
wait(interval / 5)
```

## 周期换算

`wait` 和 `hold` 在同一次执行中共用换算余量。若一次请求不足一周期，余量会带到下一次换算。`run` 和 `tap` 本身按周期推进，不消费余量。`emu.restart()` 清空余量，已用的脚本预算不会恢复。
