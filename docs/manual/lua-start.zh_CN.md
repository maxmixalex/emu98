# 1. 第一个脚本

脚本是一份由 Emu98 从上到下执行的文本文件。先在程序编辑器中新建 Lua 文件，载入一个 ROM，然后从执行按钮的菜单选择“在隔离会话中执行”。输入下面两行并执行。

```lua
local model = calc.model
print("Hello", model)
```

`local` 给这一行读到的机型标识取名为 `model`。双引号中的文字会原样输出，未加引号的 `model` 则换成刚才保存的值。右侧窗口中应出现 Hello 和机型标识。现在试着把 `model` 换成 `calc.rom.series`，比较同一台计算器的标识和系列名称。

打开一份 ROM，在计算器上进入 RUN 或 RUN-MAT，退回普通算术输入行。若输入行有尚未计算的式子，请先保存。本例会清除这一行。

## 新建文件

在 **管理 Lua 脚本** 中新建脚本，用程序编辑器打开。把下面的代码保存为 UTF-8 文件 `sum.lua`。第一次执行请选择当前会话，以便直接在主窗口观察计算器的反应。

```lua
tap "AC/ON"
tap "2"
tap "+"
tap "3"
tap "EXE"
```

屏幕应显示 5。脚本的五行依次按下并松开 [[key:AC/ON]]、[[key:2]]、[[key:+]]、[[key:3]] 和 [[key:EXE]]。Lua 允许函数在只接收一个字符串字面值时省去括号，所以最后一行也可以写成 `tap("EXE")`。

## 观察执行过程

让计算器在显示答案之前多停留一秒。把下面的程序放在原文件中，重新执行。

```lua
local before = emu.cycles
tap "AC/ON"
for _, key in ipairs({"2", "+", "3"}) do
    tap(key)
end
wait(duration.s(1))
tap "EXE"
print(emu.cycles - before)
```

`ipairs` 依次给出序号和键名，这里只用第二个值。`key` 是变量，所以调用时需要括号。`print` 的输出在 Lua 脚本窗口中，数值包括按键和等待期间经过的仿真周期。
