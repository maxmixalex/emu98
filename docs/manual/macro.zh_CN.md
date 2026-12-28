# E98MACRO BASIC 语法参考

宏文件按顺序向仿真中的计算器发送按键。运行前先确认当前界面，尤其是带有清除数据操作的宏。

## 指令索引

| 语法 | 执行效果 |
| --- | --- |
| [TAP](macro-02-keys.zh_CN.md#tap) `key` | 点按并释放 |
| [HOLD](macro-02-keys.zh_CN.md#hold) `key [, key …] FOR duration` | 同时按住，计时后释放 |
| [WAIT](macro-03-time.zh_CN.md#wait) `duration` | 延迟发送 |
| [IF](macro-04-branches.zh_CN.md#if) `test [AND test …] THEN` | 条件为真才执行块 |
| [SELECT CASE](macro-04-branches.zh_CN.md#select-case) `Calc.Rom.Series` | 按固件系列分派 |
| [SUB](macro-05-calls.zh_CN.md#sub) `name`　[CALL](macro-05-calls.zh_CN.md#call) `name` | 定义、调用无参数过程 |
| [STOP](macro-05-calls.zh_CN.md#stop) | 终止整个宏 |

方括号标出可省略的部分，省略号标出可重复的部分。`key` 取自[按键表](macro-02-keys.zh_CN.md)，`duration` 的单位为 ms 或 s。两个可读属性是 `Calc.IsOn` 和 `Calc.Rom.Series`。

## 按主题查阅

| 页面 | 查阅内容 |
| --- | --- |
| [文件与词法](macro-01-source.zh_CN.md) | 行、注释、标识符、文件位置 |
| [TAP、HOLD 与按键表](macro-02-keys.zh_CN.md) | 单键、组合键、机型差异 |
| [WAIT 与仿真时间](macro-03-time.zh_CN.md) | 单位、取值范围、等待时机 |
| [条件与机型选择](macro-04-branches.zh_CN.md) | Calc 属性、IF、AND、SELECT CASE |
| [子过程与终止](macro-05-calls.zh_CN.md) | SUB、CALL、STOP、调用深度 |
| [录制、预览与排错](macro-06-playback.zh_CN.md) | 执行状态、重放中断、诊断 |
| [文法与限制](macro-07-grammar.zh_CN.md) | 完整产生式、长度和执行限制 |
