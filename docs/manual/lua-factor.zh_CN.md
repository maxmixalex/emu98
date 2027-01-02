# 3. 把操作写成函数

录制的脚本保留了一次操作的时序。把经常变动的部分作为形参，就能重复使用同一段操作。下面让计算器在普通算术输入行依次计算两个和。

## 输入一个数

```lua
local function digits(n)
    assert(math.type(n) == "integer" and n >= 0)
    for key in tostring(n):gmatch("%d") do
        tap(key)
    end
end

local function add(a, b)
    tap "AC/ON"
    digits(a)
    tap "+"
    digits(b)
    tap "EXE"
    wait(duration.ms(500))
    print(a, b, calc.screen.hash())
end

add(12, 30)
add(43, 7)
```

`digits` 把非负整数的十进制表示逐字送入计算器。`add` 负责一整条表达式，包括开始时清除上一行。两个结果分别是 42 和 50。在脚本窗口中可以把同一组输入的摘要与另一次运行的输出相比较。

## 等待一个条件

画图所需的时间取决于式子和机器。轮询一个条件时，应规定最后检查的时刻。下例在非空白算术输入行上按清除键，最多检查 20 次，第一次看到变化就返回。

```lua
local function changed(old)
    for i = 1, 20 do
        local current = calc.screen.hash()
        if current ~= old then return i end
        wait(duration.ms(50))
    end
    error("display did not change")
end

local old = calc.screen.hash()
tap "AC/ON"
print(changed(old))
```

一次检查失败后用 `wait` 或 `run` 推进仿真。空转的 Lua 循环只会耗尽指令额度。要等待特定的画面，可以把比较条件改为和参考摘要相等。
