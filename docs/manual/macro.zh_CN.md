# E98MACRO BASIC 语法参考

宏文件按顺序向仿真中的计算器发送按键。运行前先确认当前界面，尤其是带有清除数据操作的宏。

## 指令速查

| 用途 | 写法 |
| --- | --- |
| 点按、组合键 | `TAP EXE`　`HOLD SHIFT, RIGHT FOR 1s` |
| 等待 | `WAIT 250ms` |
| 按开机状态判断 | `IF Calc.IsOn THEN` |
| 按机型分支 | `SELECT CASE Calc.Rom.Series` |
| 调用与终止 | `CALL Add`　`STOP` |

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
