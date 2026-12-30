# 1. 源文件与词法分析

## 行和注释

文件采用 UTF-8 编码。LF 和 CRLF 都可以结束一行，末行可省略换行。每个简单语句独占一行，语句不能跨行，也不能用冒号串联。词与词之间的连续空格和制表符合并为一个空格。行首空白不划分代码块。

单引号使其后到行尾的文字成为注释。空行和独占一行的注释不执行，仍计入诊断所用的源码行号。系列值使用双引号，`CASE 'GII'` 中的系列值会被当作注释忽略。

## 名称和保留字

过程名由字母、数字和下划线组成，首字符不能是十进制数字。按 UTF-16 代码单元检查字符，名称最长 64 个代码单元。关键字、属性、系列值、单位、键名和过程名均不区分大小写。下列名称不能用作过程名。

```text
AND ASSERT CALL Calc CASE DOWN END FOR HOLD IF LCD
MEM REG RUN SELECT STOP SUB TAP THEN UP WAIT
```

## 程序结构

```text
file      ::= (statement | sub_def)*
suite     ::= statement*
statement ::= simple nl | if_stmt | select_stmt
simple    ::= tap | hold | wait | call | "STOP"
            | run | down | up | assertion
```

`nl` 表示行尾，空行和注释已略去。文件顶层可以交替出现语句和子过程定义，执行从第一条顶层语句开始。整个文件先完成语法检查和过程名解析，再开始发送按键或执行测试。
