# CASIO BASIC 语法参考

**PRGM** 在计算器中逐条执行记号化的程序。以下采用 Emu98 编辑器的输入形式，以 fx-9860GIII 系列软件手册第 8 章为基准。可用指令取决于机型和 OS。运行示例会修改同名变量、数据区和绘图设置。

## 按命令查阅

| 类别 | 语句、函数与运算符 |
| --- | --- |
| 语句 | [→　:　◢　?　⇒](basic-13-statements.zh_CN.md)　[记号编码](basic-02-tokens.zh_CN.md) |
| 控制流 | [If](basic-04-tests.zh_CN.md#if)　[For](basic-05-loops.zh_CN.md#for)　[While](basic-05-loops.zh_CN.md#while)　[Do](basic-05-loops.zh_CN.md#do)　[Break](basic-05-loops.zh_CN.md#break) |
| 跳转 | [Lbl　Goto　Isz　Dsz　Menu](basic-06-labels.zh_CN.md)　[Prog　Return　Stop](basic-07-calls.zh_CN.md) |
| 数值 | [Abs　Int　Intg　Frac](basic-14-numbers.zh_CN.md)　[角度与显示](basic-03-values.zh_CN.md)　[RanInt#](basic-14-numbers.zh_CN.md#ranint) |
| 数据 | [List](basic-09-arrays.zh_CN.md#list)　[Mat](basic-09-arrays.zh_CN.md#mat)　[Fill　Augment　Trn](basic-15-transform.zh_CN.md)　[Str](basic-10-strings.zh_CN.md) |
| 屏幕和键盘 | [Locate　Getkey](basic-08-console.zh_CN.md)　[ViewWindow　Text　PxlTest](basic-11-graphics.zh_CN.md) |
| 外设 | [Send　Receive　OpenComport38k](basic-12-debug.zh_CN.md) |

**记法**　命令按计算器上的名称书写。小写的 `expr`、`target` 等表示需要替换的成分。语法框中的换行表示语句边界。示例里的列表下标方括号和矩阵外层方括号需要原样输入。

## 按主题查阅

| 页面 | 查阅内容 |
| --- | --- |
| [程序、语句与文件](basic-01-program.zh_CN.md) | PRGM、G1M、注释和语句分隔符 |
| [记号和字符编码](basic-02-tokens.zh_CN.md) | 输入命令、减号、负号和十六进制转义 |
| [数值、变量与运算](basic-03-values.zh_CN.md) | 赋值、优先级、角度和显示精度 |
| [比较与条件分支](basic-04-tests.zh_CN.md) | 逻辑值、⇒、If、Then、Else 和 IfEnd |
| [循环与中断](basic-05-loops.zh_CN.md) | For、While、Do、Break 和边界值 |
| [标签、计数与菜单](basic-06-labels.zh_CN.md) | Lbl、Goto、Isz、Dsz 和 Menu |
| [子程序与返回](basic-07-calls.zh_CN.md) | Prog、Return、Stop 和共享变量 |
| [文本屏与按键](basic-08-console.zh_CN.md) | ?、◢、ClrText、Locate 和 Getkey |
| [列表与矩阵](basic-09-arrays.zh_CN.md) | List、Mat、Dim、Seq、聚合与排序 |
| [字符串](basic-10-strings.zh_CN.md) | Str、连接、截取、查找和比较 |
| [绘图与像素](basic-11-graphics.zh_CN.md) | ViewWindow、Plot、Pxl、Text 和 F-Line |
| [通信、调试与错误](basic-12-debug.zh_CN.md) | 串口、运行控制、断点和错误定位 |
| [语句结构和求值](basic-13-statements.zh_CN.md) | 分隔符、跳过范围、求值和输出 |
| [数值函数](basic-14-numbers.zh_CN.md) | 参数范围、舍入、组合、随机数 |
| [列表统计与矩阵变换](basic-15-transform.zh_CN.md) | 结果形状、维数、原地修改与副本 |
