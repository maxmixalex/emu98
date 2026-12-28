# 1. 词法分析

```text
name       ::= (letter | "_") (letter | digit | "_")*
comment    ::= "'" non_newline*
line       ::= [statement] [comment] newline
```

在 **工具 → 键盘宏 → 管理键盘宏** 中新建宏，或将内置宏另存为用户副本。个人数据目录下的 `macro` 存放 `.e98macro` 文件。文件名去掉扩展名后就是宏名。

## 宏编辑器快捷键

以下为编辑器内置快捷键，在源码区获得焦点时使用。

| 操作 | 按键 |
| --- | --- |
| 补全、转到子过程定义 | Ctrl+Space、F12 |
| 手动显示参数提示 | Ctrl+Shift+Space |
| 有多个重载时切换签名 | Alt+↑ / Alt+↓ |
| 调整字号 | Ctrl+滚轮 |
| 还原默认字号 | Ctrl+0 |

## 一行一条指令

文件采用 UTF-8，支持 LF、CRLF。空行和行首缩进不影响执行。用空格或制表符分隔单词。单引号至行尾为**注释**。关键字、属性、系列值、按键及子过程名均不区分大小写。

```basic
' RUN-MAT
TAP 7
TAP EXE  ' 7
```

禁止跨行续写或用冒号拼接指令。由开始行和结束行界定代码块，参见[完整文法](macro-06-grammar.zh_CN.md)。

## 子过程名

首字符为字母或下划线，后续可含数字。长度上限为 64 个 UTF-16 代码单元。同名子过程只能定义一次。保留字如下。

```text
Calc TAP HOLD FOR WAIT IF AND THEN END
SELECT CASE STOP SUB CALL
```

[目录](macro.zh_CN.md)　[按键语句 ›](macro-02-keys.zh_CN.md)
