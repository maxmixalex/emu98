# 6. 完整文法与实现限制

本章汇总前几章的语法。产生式中的符号遵循[标记约定](macro.zh_CN.md)。解析器先去掉注释和空行，合并词间空白，再按行识别语句。文法保留了有意义的换行，用 `nl` 表示。文件末尾可以代替最后一个换行符。

## 词法元素

```text
name      ::= initial (letter | number | "_")*
initial   ::= letter | "_" | non_decimal_number
comment   ::= "'" non_newline*
digit     ::= "0" | "1" | "2" | "3" | "4"
            | "5" | "6" | "7" | "8" | "9"
digits    ::= digit+
fraction  ::= digit [digit [digit]]
duration  ::= digits "ms" | digits ["." fraction] "s"
series    ::= '"G"' | '"GII"' | '"GIII"'
```

`letter` 和 `number` 分别表示 UTF-16 单个代码单元所表示的 Unicode 字母和数字。`non_decimal_number` 是 `number` 中不属于十进制数码的字符。时间字面量只接受 ASCII 数字。`non_newline` 表示换行符之外的字符。源文件中不能出现空字符 U+0000。

关键字、属性和名称按忽略大小写的方式比较。`name` 还必须满足[保留字](macro-01-source.zh_CN.md)的限制。`series` 的双引号是源代码的一部分。`key` 表示[键名表](macro-02-keys.zh_CN.md)中的一个名称。

## 语句和定义

```text
file        ::= (statement | sub_def)*
suite       ::= statement*
statement   ::= simple nl | if_stmt | select_stmt
simple      ::= tap_stmt | hold_stmt | wait_stmt
              | call_stmt | "STOP"
tap_stmt    ::= "TAP" key
hold_stmt   ::= "HOLD" key ("," key)* "FOR" duration
wait_stmt   ::= "WAIT" duration
if_stmt     ::= "IF" condition "THEN" nl suite "END IF" nl
condition   ::= test ("AND" test)*
test        ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl
                case+ "END SELECT" nl
case        ::= "CASE" series nl suite
sub_def     ::= "SUB" name nl suite "END SUB" nl
call_stmt   ::= "CALL" name
```

`suite` 可以为空。`SELECT CASE` 至少要包含一个 `CASE`，即使该分支没有语句。`sub_def` 只出现在 `file` 的产生式中，所以无法在一个块内再定义子过程。

## 检查范围

读入文件时，Emu98 先检查所有行的结构、关键字和参数，再查找每个 `CALL` 的目标，检查整个文件的调用关系。重复的过程名、重复的 `CASE` 值、同一 `HOLD` 中重复的键以及递归调用都属于错误。`STOP` 之后和未被调用的子过程中的源代码也要通过检查。

键名有两个层次的检查。拼写必须属于支持的键名集合。重放时，当前机型还必须具有即将发送的按键。例如，某个分支中的 `TAP LIGHT` 在跳过该分支时不会要求机器具有背光键。

## 实现限制

| 对象 | 限制 |
| --- | --- |
| 源文件 | UTF-8 编码后至多 1 MiB，按换行符分割后至多 65536 行 |
| 单行、子过程名 | 分别至多 2048、64 个 UTF-16 代码单元 |
| 源代码块的嵌套 | 8 层。`SUB`、`IF`、`SELECT` 和当前 `CASE` 各占一层 |
| 调用深度 | 16 个尚未返回的 `CALL` |
| 单次持续时间 | `WAIT` 为 0 至 600000 毫秒，`HOLD` 为 1 至 600000 毫秒 |
| 录制 | 4096 个按键事件，按下和松开分别计数 |
| 预览 | 最多展开 4096 个操作，`TAP`、`HOLD` 和 `WAIT` 各算一次 |
| 两次操作间的控制流 | 寻找下一次操作时，最多处理 131071 个源代码行位置 |

录制上限和预览上限以不同的单位计数。一次双键长按会产生两次按下和两次松开，写入文件后可能只有一条 `HOLD`。相反，写在子过程中的一条 `WAIT`，每调用一次就在预览中计为一次操作。超过预览上限时，重放仍然可以继续执行后面的操作。

最后一项限制约束的是解释器为了找到下一次按键或等待所做的工作。例如，多层子过程反复调用空过程，即使没有递归，也可能超出这个限制。实际经过的仿真时间和文件中的物理行数都不能单独决定这个计数。
