# E98MACRO BASIC 参考手册

E98MACRO BASIC 源文件定义一组按键操作。每次重放从第一条顶层语句开始。子过程体仅在调用时执行。宏没有变量、返回值或隐含的循环。

仅有两个只读属性，即 `Calc.IsOn` 和 `Calc.Rom.Series`。按键名称表示当前计算器上的实体键。

## 语言参考手册

[1. 词法分析](macro-01-source.zh_CN.md)　宏编辑器快捷键、一行一条指令、子过程名

[2. 按键语句](macro-02-keys.zh_CN.md)　TAP、HOLD、按键名称

[3. 时间与等待语句](macro-03-time.zh_CN.md)　WAIT、时间字面量、执行顺序

[4. 条件语句](macro-04-branches.zh_CN.md)　只读属性、IF、SELECT CASE

[5. 子过程定义与调用](macro-05-calls.zh_CN.md)　SUB、CALL、STOP

[6. 完整文法与实现限制](macro-06-grammar.zh_CN.md)　上限、静态约束

## 解释器的使用

[7. 录制器与重放器](macro-07-playback.zh_CN.md)　录制结果、预览与重放、诊断

## 标记约定

产生式的 `::=` 左侧给出语法类别名。引号内的文字按原样书写。并列表示顺序，`|` 分隔备选项，方括号表示可选部分，`*` 表示零次或多次，`+` 表示至少一次，圆括号用于分组。调用签名中的方括号标出可选参数。程序示例中的方括号则是源码的一部分。
