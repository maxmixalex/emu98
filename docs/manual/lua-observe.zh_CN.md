# 2. 从观察到断言

脚本读到的屏幕是一幅位图。对于屏幕测试，先确定要验证的是显示发生了变化，还是最终画面和已知正确的画面完全相同。

## 比较两个时刻

在 RUN-MAT 的普通计算行执行。先清空输入行，等待屏幕稳定，再记录画面。

```lua
tap "AC/ON"
wait(duration.ms(400))
local blank = calc.screen.hash()
tap "8"
wait(duration.ms(400))
local entered = calc.screen.hash()
assert(entered ~= blank, "display unchanged")
print(blank, entered)
```

`local` 保留了读取时的结果。第二次调用 `hash()` 读取新画面。若两个摘要相同，`assert` 将停止脚本，并指出失败所在的行。若它们不同，只能确认至少一个像素改变了。闪烁的光标也足以改变摘要。

## 选择隔离会话

在运行目标中选隔离会话，再执行一次。新会话从当前状态开始，脚本的输入和等待在副本上完成。观察结果应从脚本输出读取。以后要重复同一项测试，可以先恢复到保存的起始状态，再执行脚本。

```lua
assert(emu.isolated, "select an isolated session")
local start = emu.cycles
run(1000)
local elapsed = emu.cycles - start
assert(elapsed >= 1000, "execution stopped early")
print(elapsed, calc.cpu.pc)
```

先验证运行目标，再让计算器执行一段时间。最后打印实际经过的周期数和停止时的程序计数器。程序计数器的值取决于开始时运行的程序。
