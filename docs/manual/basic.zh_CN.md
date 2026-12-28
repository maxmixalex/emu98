# CASIO BASIC 参考手册

CASIO BASIC 程序是有名称的计算器记号序列，由操作系统按顺序解释执行。本手册说明黑白 fx-9860G 系列 PRGM 模式共用的语法、主要命令和 Emu98 的记号表示。

## 语言参考手册

[1. 程序与文件](basic-01-program.zh_CN.md)　程序名与保存格式、从上往下执行

[2. 词法分析与记号流](basic-02-tokens.zh_CN.md)　键盘输入对照、三种横线、显式编码

[3. 表达式与赋值](basic-03-values.zh_CN.md)　表达式 → 目标、常用运算的结合次序、会影响结果的设置

[4. 语句与求值顺序](basic-04-statements.zh_CN.md)　语句边界、单步推演、常见误用

[5. 条件执行](basic-05-tests.zh_CN.md)　条件的值、条件 ⇒ 单条语句、If 条件块

[6. 循环语句](basic-06-loops.zh_CN.md)　For、While、Do

[7. 标签与控制转移](basic-07-labels.zh_CN.md)　Lbl 与 Goto、Isz 与 Dsz、Menu

[8. 子程序与终止](basic-08-calls.zh_CN.md)　通过变量传值、调用的副作用

## 内置命令与函数

[9. 文本输入与输出](basic-09-console.zh_CN.md)　输入与显示、Getkey

[10. 列表与矩阵](basic-10-arrays.zh_CN.md)　List、Seq、Sum 和 Prod、Mat

[11. 字符串操作](basic-11-strings.zh_CN.md)　字符串函数、StrSrc、StrJoin

[12. 绘图与坐标系](basic-12-graphics.zh_CN.md)　数学坐标、屏幕坐标

[13. 数值函数](basic-13-numbers.zh_CN.md)　整数和小数部分、幂、指数和三角函数、RanInt

[14. 统计与矩阵运算](basic-14-transform.zh_CN.md)　列表结果、改写与返回、维数检查

## 调试器参考

[15. 源码位置与断点](basic-15-debug.zh_CN.md)　通信命令、程序编辑器快捷键、根据错误定位

## 标记约定

产生式的 `::=` 左侧给出语法类别名。引号内的文字按原样书写。并列表示顺序，`|` 分隔备选项，方括号表示可选部分，`*` 表示零次或多次，`+` 表示至少一次，圆括号用于分组。调用签名中的方括号标出可选参数。程序示例中的方括号则是源码的一部分。
