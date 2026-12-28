# 6. 完整文法与实现限制

下列文法省略无语义的空白与空行。末行非空时，文件结束隐含一次换行。key 取第 2 章按键名称表中的一个名称。

```text
file      ::= (statement | sub_def)*
suite     ::= statement*
statement ::= (tap_stmt | hold_stmt | wait_stmt | call_stmt | stop_stmt) nl
            | if_stmt | select_stmt
name       ::= (letter | "_") (letter | digit | "_")*
comment    ::= "'" non_newline*
nl         ::= [comment] newline
tap_stmt  ::= "TAP" key
hold_stmt ::= "HOLD" key ("," key)* "FOR" duration
wait_stmt ::= "WAIT" duration
duration  ::= digits "ms" | digits ["." fraction] "s"
digits    ::= digit+
fraction  ::= digit [digit [digit]]
if_stmt     ::= "IF" condition "THEN" nl suite "END IF" nl
condition   ::= test ("AND" test)*
test        ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl case+ "END SELECT" nl
case        ::= "CASE" series nl suite
series      ::= '"G"' | '"GII"' | '"GIII"'
sub_def   ::= "SUB" name nl suite "END SUB" nl
call_stmt ::= "CALL" name
stop_stmt ::= "STOP"
```

## 上限

| 项目 | 上限 |
| --- | --- |
| 文件 | 1 MiB，65 536 行 |
| 每行 | 2 048 个 UTF-16 代码单元 |
| 块嵌套 | 8 层，CASE 占一层 |
| 子过程调用 | 16 层 |
| 单次等待或按住 | 600 秒 |
| 录制或预览 | 4 096 个按键事件或预览操作 |
| 两次操作间 | 执行到第 131 072 行时终止 |

## 静态约束

解析器在全部顶层定义中查找调用目标，包括调用之后的定义。同名子过程不能重复定义。CASE 属于最内层的 SELECT，同一 SELECT 内的系列值不能重复。

[目录](macro.zh_CN.md)　[‹ 子过程定义与调用](macro-05-calls.zh_CN.md)　[录制器与重放器 ›](macro-07-playback.zh_CN.md)
