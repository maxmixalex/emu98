# 1. 程序与文件

```text
program ::= [statement] (separator [statement])*
```

## 程序名与保存格式

在 **工具 → 程序编辑器** 中选择 CASIO BASIC。程序名占 **1 至 8 个计算器字节**。双字节符号占两个位置。程序保存在主存储器的 PROGRAM 组中。

| 格式 | 行为 |
| --- | --- |
| `.g1m` | 一个容器可含多个程序。打开时选定条目，保存时保留其他条目。 |
| `.bas` | UTF-8 源码。发送时按计算器的记号表编码。 |

## 从上往下执行

换行和冒号分隔语句。同一行从左到右执行。缩进不界定代码块。单引号引出注释，建议独占一行。双引号中的单引号属于字符串。

```basic
' TRIANGULAR NUMBER
0→S:5→N
For 1→I To N
S+I→S
Next
S◢
```

本例先将 S 清零，再从 1 加到 5。`◢` 显示 15 并等待 EXE。循环变量 I 的取值见 [For](basic-06-loops.zh_CN.md)。

[目录](basic.zh_CN.md)　[词法分析与记号流 ›](basic-02-tokens.zh_CN.md)
