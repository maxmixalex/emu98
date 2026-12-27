# E98MACRO BASIC 语法参考

E98MACRO BASIC 用来重放计算器按键。每个宏由一段顺序执行的主程序和可选的子过程组成。按键作用于当前仿真会话，执行结果取决于计算器当时显示的界面。

在 **工具 → 键盘宏 → 管理键盘宏** 中新建宏，或用 **另存为** 复制内置宏。编辑器工具栏上的问号可打开本页。工具栏右上角显示正在执行的操作和源代码行号。单击旁边的停止按钮可撤销排队中的按键并松开宏按住的键。

## 文件、行与注释

用户宏存放在个人数据目录的 macro 文件夹下，文件名去掉 **.e98macro** 后缀即为宏名。文件使用 UTF-8 编码，换行符可以是 LF 或 CRLF。每行写一条指令或一个块标记，不可用冒号连接指令，也不可跨行续写。空行和行首缩进不影响执行。

**单引号** 从出现处开始注释，直到本行结束。关键字、按键名、属性名、系列字符串和子过程名均不区分大小写。相邻单词之间用空格或制表符分隔。

```basic
' 依次点按两个键
TAP 7
TAP EXE   ' 执行
```

## 语法总表

下面用小写英文单词表示语法成分。方括号表示可选，花括号表示可重复零次或多次，竖线表示任选一项。nl 表示换行，最后一行可直接以文件结尾。说明符号不写入脚本。

```text
file       = { statement | sub }
block      = { statement }
statement  = TAP key nl
           | HOLD key { , key } FOR duration nl
           | WAIT duration nl
           | STOP nl
           | CALL name nl
           | IF condition THEN nl block END IF nl
           | SELECT CASE Calc.Rom.Series nl
             branch { branch } END SELECT nl
branch     = CASE series nl block
sub        = SUB name nl block END SUB nl
condition  = test { AND test }
test       = Calc.IsOn | Calc.Rom.Series <> series
series     = "G" | "GII" | "GIII"
duration   = digits ms | digits [ . fraction ] s
```

文件和块内均可插入空行与注释。digits 是一位或多位十进制数字，fraction 是一至三位十进制数字。时长的数字、小数点与单位之间不得插入空格。name 是子过程名，key 取自下文的按键表。

## TAP

**TAP** 点按一个键。仿真器负责松键。连续点按多个键时，每个键单独写一行。方向键按其名称书写，加减乘除键按符号书写。

```basic
TAP 2
TAP +
TAP 3
TAP EXE
```

点按会进入计算器的按键队列。菜单切换、开机、关机等操作可能需要额外的等待时间。

## HOLD 和 FOR

**HOLD** 同时按住一个或多个按键，在 **FOR** 指定的时间后一起松开。按键之间用英文逗号分隔。同一个键不得重复。持续时间最短 1 毫秒，最长 600 秒。

```basic
HOLD DOWN FOR 500ms
HOLD SHIFT, RIGHT FOR 1.3s
```

英文逗号出现在按键位置时表示逗号键。单独点按写作 TAP , 。同时按 SHIFT 和逗号键时，用第一个逗号分隔，第二个逗号表示按键。

```basic
HOLD SHIFT, , FOR 200ms
```

## WAIT 与时间单位

**WAIT** 在指定的仿真时间内不再发送新按键。计时从本条指令开始。此前已排队的点按仍会完成。等待时间可为零，最长 600 秒。

**ms** 表示整数毫秒，**s** 表示秒。秒数最多保留三位小数。以下两行各等待 2450 毫秒。省略单位、使用负数、指数记法或更细的精度均会报错。

```basic
WAIT 2450ms
WAIT 2.45s
```

计时依据计算器时钟。提高仿真速度会缩短现实中的等待时间。暂停仿真会停止重放。

## Calc 的只读属性

**Calc.IsOn** 是布尔值。当计算器显示已开启，且处理器不在深度待机中时为真。执行过程到达 IF 时读取。关机按键之后如需检查状态，应先给系统留出关机时间。

**Calc.Rom.Series** 是当前 ROM 对应的系列字符串。首代 fx-9860G 系列为 "G"，fx-9860GII 系列为 "GII"，fx-9860GIII 系列为 "GIII"。GII 的 SH3 与 SH4 型号都返回 "GII"。更换皮肤不会改变系列值。

属性直接写在条件或选择语句中，末尾不加圆括号。没有加载 ROM 时只能编辑与预览，预览按关机且系列未知处理。

## IF、AND 与 END IF

**IF** 用条件决定是否执行一段指令。**THEN** 必须写在条件行末尾，**END IF** 另起一行。可直接测试 Calc.IsOn，也可使用 **<>** 判断系列与某个双引号字符串是否不同。用 **AND** 连接多个测试，全部成立时才进入代码块。条件不成立时从 END IF 之后继续。

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

若要对某个确切的系列执行操作，使用 SELECT CASE。语言没有 ELSE、变量赋值或通用表达式求值。

## SELECT CASE 与 END SELECT

**SELECT CASE** 按 Calc.Rom.Series 选择分支。每个 **CASE** 后只能写一个系列字符串，且同一块内不能重复。至少写一个 CASE。最后用 **END SELECT** 结束整个选择块。

进入选择块时只读取一次系列。执行完匹配分支后直接跳到 END SELECT 之后，不继续执行其余分支。没有匹配项时跳过整个块。

```basic
SELECT CASE Calc.Rom.Series
    CASE "GIII"
        TAP F1
    CASE "GII"
        TAP 5
END SELECT
```

## SUB、CALL 与 END SUB

**SUB** 声明无参数的子过程，必须放在文件最外层。名字以字母或下划线开头，后面可用字母、数字或下划线，最多 64 个 UTF-16 代码单元。名字不可重复，也不可使用关键字或 Calc。

**CALL** 从子过程的第一条指令开始执行，到达 **END SUB** 后，返回 CALL 的下一行。声明可以位于调用之前或之后。执行主程序时会跳过声明。子过程可以调用其他子过程，但不允许直接或间接递归。

```basic
CALL TwoSevens
TAP EXE

SUB TwoSevens
    TAP 7
    TAP 7
END SUB
```

## STOP

**STOP** 立即结束整个宏，即使这条指令写在子过程里。无需在主程序末尾补写 STOP。以下例子在第一代机型上会结束执行，在 GII 和 GIII 上会点按 MENU。

```basic
IF Calc.Rom.Series <> "GII" AND Calc.Rom.Series <> "GIII" THEN
    STOP
END IF
TAP MENU
```

## 按键名称

以下是标准键盘与 fx-FD10 Pro 共用的名称。带斜杠或下划线的名字是一个完整的键。按键指向计算器的物理键位，与电脑上的键盘快捷键无关。

```text
F1 F2 F3 F4 F5 F6
SHIFT OPTN MENU AC/ON ALPHA EXIT DEL
UP DOWN LEFT RIGHT
0 1 2 3 4 5 6 7 8 9
+ - * / . , SQUARE EXE
```

标准图形计算器键盘另有以下键。XTT 表示变量键，FD 表示分数与小数转换，NEG 表示负号键，减法使用减号键。

```text
VARS XTT LOG LN SIN COS TAN FRAC FD
( ) STORE ^ EXP NEG
```

fx-FD10 Pro 另有以下键。三个 SIDE 键分别对应侧面的上、下和执行键。

```text
PROG DMS ANS SIDE_UP SIDE_DOWN SIDE_EXE
```

## 录制、预览和错误

录制按仿真毫秒记录。按住的键集合变化时，录制器将前一段写成 HOLD，空闲间隔写成 WAIT。按下和松开之间不足一个仿真毫秒时写成 TAP。录制最多收集 4096 次按下或松开事件，每次间隔最多记录 600 秒。

预览从打开宏时的计算器状态推演分支，不向计算器发送按键。预览中的时间为首次执行该行前，按 HOLD 与 WAIT 累加的时长。多次执行的行另标次数。预览最多列出前 4096 个操作。重放会重新读取运行状态，先前的按键可能使后面的条件结果改变。

脚本最大 1 MiB，最多 65536 行，每行最多 2048 个 UTF-16 代码单元。块最多嵌套 8 层，每个 CASE 也占一层。子过程调用最多嵌套 16 层。相邻两次按键或等待之间若达到 131072 条源行，执行会终止。

保存或重放前会检查所有分支，包括不会执行的分支。未定义的按键、重复的分支和找不到的子过程都会报告行号。按 F8 跳到出错行，按 F12 或按住 Ctrl 单击子过程名跳到定义。

## 示例与安全提示

在 RUN 或 RUN-MAT 的空白输入行重放以下例子。它仅在已开机的 GII 和 GIII 上输入并执行 2 + 3。按键宏直接操作仿真中的计算器，请先确认起始界面与宏的用途相符。

```basic
IF Calc.Rom.Series <> "GII" AND Calc.Rom.Series <> "GIII" THEN
    STOP
END IF

IF Calc.IsOn THEN
    CALL Add
END IF

SUB Add
    TAP 2
    TAP +
    TAP 3
    TAP EXE
END SUB
```

内置 OS ERROR 宏需要冷启动，Emu98 会先请求确认。自行复制出的脚本仅重放按键。内置的自检宏可能清除计算器数据，重放前请先备份。识别到 GIII 的工厂自检按键序列时，Emu98 会在发出最后一个按键前请求确认。
