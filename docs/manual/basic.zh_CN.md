# Casio BASIC 文档

Casio BASIC 是图形计算器 PRGM 模式使用的编程语言。初次编写程序，可以从每月结息的例子开始，了解计算器如何读取输入、保存结果和重复计算。查询命令时，按用途选择相应章节。

## 在计算器上编程

- [1. 程序与文件](basic-01-program.zh_CN.md)
  - [第一个程序](basic-01-program.zh_CN.md#section-1)
  - [每月结息](basic-01-program.zh_CN.md#section-2)
  - [程序名与文件](basic-01-program.zh_CN.md#section-3)

## 语言参考手册

- [2. 词法分析与记号流](basic-02-tokens.zh_CN.md)
  - [从源码到程序](basic-02-tokens.zh_CN.md#section-1)
  - [键盘输入对照](basic-02-tokens.zh_CN.md#section-2)
  - [三种横线](basic-02-tokens.zh_CN.md#section-3)
  - [显式编码](basic-02-tokens.zh_CN.md#section-4)
  - [记号的同一性](basic-02-tokens.zh_CN.md#section-5)
  - [命令与字符串](basic-02-tokens.zh_CN.md#section-6)
  - [交换源码](basic-02-tokens.zh_CN.md#section-7)

- [3. 表达式与赋值](basic-03-values.zh_CN.md)
  - [表达式 → 目标](basic-03-values.zh_CN.md#section-1)
  - [常用运算的结合次序](basic-03-values.zh_CN.md#section-2)
  - [会影响结果的设置](basic-03-values.zh_CN.md#section-3)
  - [交换两个变量](basic-03-values.zh_CN.md#section-4)
  - [元素与整个对象](basic-03-values.zh_CN.md#section-5)

- [4. 语句与求值顺序](basic-04-statements.zh_CN.md)
  - [语句边界](basic-04-statements.zh_CN.md#section-1)
  - [单步推演](basic-04-statements.zh_CN.md#section-2)
  - [常见误用](basic-04-statements.zh_CN.md#section-3)
  - [显示结果后继续计算](basic-04-statements.zh_CN.md#section-4)
  - [语句与源码行](basic-04-statements.zh_CN.md#section-5)

- [5. 条件执行](basic-05-tests.zh_CN.md)
  - [条件的值](basic-05-tests.zh_CN.md#section-1)
  - [单条语句的条件执行](basic-05-tests.zh_CN.md#section-2)
  - [If](basic-05-tests.zh_CN.md#section-3)
  - [只在有定义时求值](basic-05-tests.zh_CN.md#section-4)

- [6. 循环语句](basic-06-loops.zh_CN.md)
  - [For](basic-06-loops.zh_CN.md#section-1)
  - [While](basic-06-loops.zh_CN.md#section-2)
  - [Do](basic-06-loops.zh_CN.md#section-3)
  - [Break](basic-06-loops.zh_CN.md#section-4)
  - [逐项处理输入](basic-06-loops.zh_CN.md#section-5)

- [7. 标签与控制转移](basic-07-labels.zh_CN.md)
  - [Lbl 与 Goto](basic-07-labels.zh_CN.md#section-1)
  - [Isz 与 Dsz](basic-07-labels.zh_CN.md#section-2)
  - [Menu](basic-07-labels.zh_CN.md#section-3)
  - [返回菜单](basic-07-labels.zh_CN.md#section-4)

- [8. 子程序与终止](basic-08-calls.zh_CN.md)
  - [通过变量传值](basic-08-calls.zh_CN.md#section-1)
  - [调用与返回](basic-08-calls.zh_CN.md#section-2)
  - [调用深度与变量](basic-08-calls.zh_CN.md#section-3)

## 内置命令与函数

- [9. 文本输入与输出](basic-09-console.zh_CN.md)
  - [输入与显示](basic-09-console.zh_CN.md#section-1)
  - [Getkey](basic-09-console.zh_CN.md#section-2)
  - [Locate](basic-09-console.zh_CN.md#section-3)
  - [按一次键计一次数](basic-09-console.zh_CN.md#section-4)

- [10. 列表与矩阵](basic-10-arrays.zh_CN.md)
  - [List](basic-10-arrays.zh_CN.md#section-1)
  - [Seq、Sum 和 Prod](basic-10-arrays.zh_CN.md#section-2)
  - [Mat](basic-10-arrays.zh_CN.md#section-3)
  - [列表与矩阵的转换](basic-10-arrays.zh_CN.md#section-4)
  - [结果存储与清除](basic-10-arrays.zh_CN.md#section-5)

- [11. 字符串操作](basic-11-strings.zh_CN.md)
  - [字符串函数](basic-11-strings.zh_CN.md#section-1)
  - [StrSrc](basic-11-strings.zh_CN.md#section-2)
  - [StrJoin](basic-11-strings.zh_CN.md#section-3)
  - [StrCmp、StrUpr 和 StrLwr](basic-11-strings.zh_CN.md#section-4)
  - [StrRotate 和 StrShift](basic-11-strings.zh_CN.md#section-5)
  - [Exp](basic-11-strings.zh_CN.md#section-6)

- [12. 绘图与坐标系](basic-12-graphics.zh_CN.md)
  - [数学坐标](basic-12-graphics.zh_CN.md#section-1)
  - [屏幕坐标](basic-12-graphics.zh_CN.md#section-2)
  - [点、直线和圆](basic-12-graphics.zh_CN.md#section-3)
  - [从数据点绘制折线](basic-12-graphics.zh_CN.md#section-4)
  - [函数图与统计图](basic-12-graphics.zh_CN.md#section-5)

- [13. 数值函数](basic-13-numbers.zh_CN.md)
  - [整数和小数部分](basic-13-numbers.zh_CN.md#section-1)
  - [幂、指数和三角函数](basic-13-numbers.zh_CN.md#section-2)
  - [RanInt](basic-13-numbers.zh_CN.md#section-3)
  - [最大公约数与最小公倍数](basic-13-numbers.zh_CN.md#section-4)
  - [阶乘、排列与组合](basic-13-numbers.zh_CN.md#section-5)
  - [显示精度与舍入](basic-13-numbers.zh_CN.md#section-6)

- [14. 统计与矩阵运算](basic-14-transform.zh_CN.md)
  - [列表结果](basic-14-transform.zh_CN.md#section-1)
  - [改写与返回](basic-14-transform.zh_CN.md#section-2)
  - [维数检查](basic-14-transform.zh_CN.md#section-3)
  - [按频数计算中位数](basic-14-transform.zh_CN.md#section-4)
  - [行变换](basic-14-transform.zh_CN.md#section-5)
  - [用增广矩阵解方程组](basic-14-transform.zh_CN.md#section-6)

## 在 Emu98 中调试

- [15. 源码位置与断点](basic-15-debug.zh_CN.md)
  - [通信命令](basic-15-debug.zh_CN.md#section-1)
  - [程序编辑器快捷键](basic-15-debug.zh_CN.md#section-2)
  - [根据错误定位](basic-15-debug.zh_CN.md#section-3)
  - [条件断点](basic-15-debug.zh_CN.md#section-4)
  - [查找和替换](basic-15-debug.zh_CN.md#section-5)

## 标记约定

产生式的 `::=` 左侧给出语法类别名。引号内的文字按原样书写。并列表示顺序，`|` 分隔备选项，方括号表示可选部分，`*` 表示零次或多次，`+` 表示至少一次，圆括号用于分组。调用签名中的方括号标出可选参数。程序示例中的方括号则是源码的一部分。
