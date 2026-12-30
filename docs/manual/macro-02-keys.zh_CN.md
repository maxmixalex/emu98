# 2. 按键语句

按键语句把输入送到计算器的键盘。`TAP` 完成一次点按，`HOLD` 使一个或多个键在指定时间内保持按下。两条语句都使用计算器的物理键名。修改电脑键盘的快捷键映射不会改变宏的含义。

```text
tap_stmt  ::= "TAP" key
hold_stmt ::= "HOLD" key ("," key)* "FOR" duration
```

## TAP

`TAP key`

将一次点按加入队列。每条语句只接受一个键名。Emu98 依次处理队列中的各次按下和松开，因而可以连续提交两次相同的键。

在 RUN-MAT 的空白输入行重放下面的宏，计算器会收到数字 `11`，再对它求平方。

```basic
TAP 1
TAP 1
TAP SQUARE
TAP EXE
```

键面上方的标记通常表示要用前缀键调用的功能。例如要使用 [[key:MENU]] 上方的功能，先点按 [[key:SHIFT]]，松开后再点按 [[key:MENU]]。这两个动作写成两条语句。

```basic
TAP SHIFT
TAP MENU
```

## HOLD

`HOLD key [, key …] FOR duration`

同时按下列出的所有键，在给定的[时间](macro-03-time.zh_CN.md)结束时一并释放。持续时间至少为 1 毫秒，最长为 600 秒。按住方向键时，光标是否连续移动、经过多久开始连发，由计算器当前的应用决定。

```basic
HOLD RIGHT FOR 0.4s
```

若两个键必须同时处于按下状态，应把它们写在同一个 `HOLD` 中。例如，下面的语句使键盘在 200 毫秒内同时报告两个方向键。拆成两条 `HOLD` 时，第一个键在第二个键按下之前就已释放。

```basic
HOLD UP, RIGHT FOR 200ms
```

同一条语句不能重复列出一个键。键名之间用半角逗号分隔。逗号本身也可以作键名，在语法要求出现键名的位置就表示逗号键。

```basic
TAP ,
HOLD SHIFT, , FOR 200ms
```

第二行的第一个逗号分隔两个键名，第二个逗号是键名。`HOLD SHIFT, FOR 200ms` 缺少第二个键名。

## 键名表

| 键盘 | 可用名称 |
| --- | --- |
| 所有布局的数字键和运算键 | `0` 至 `9`，`.`、`,`、`+`、`-`、`*`、`/`、`SQUARE` |
| 所有布局的功能键 | `F1` 至 `F6`，`SHIFT`、`ALPHA`、`OPTN`、`MENU`、`AC/ON`、`EXIT`、`DEL`、`EXE` |
| 所有布局的方向键 | `UP`、`DOWN`、`LEFT`、`RIGHT` |
| 标准布局和 [[model:fx-9860G Slim]] | `VARS`、`XTT`、`LOG`、`LN`、`SIN`、`COS`、`TAN`、`FRAC`、`FD`、`(`、`)`、`STORE`、`^`、`EXP`、`NEG` |
| [[model:fx-9860G Slim]] 另有 | `HELP`、`LIGHT` |
| [[model:fx-FD10 Pro]] 另有 | `PROG`、`DMS`、`ANS`、`SIDE_UP`、`SIDE_DOWN`、`SIDE_EXE` |

在标准布局上，`XTT` 对应标有 X、θ、T 的键，`FD` 切换分数与小数，`STORE` 对应赋值箭头。`NEG` 输入负号，`-` 输入减号。`AC/ON` 是一个完整的键名。`SIDE_EXE` 和 `EXE` 对应不同的按键触点。

解析源文件时，Emu98 检查所有键名的拼写。具体机型还决定了哪些键实际存在。例如 `LIGHT` 是合法的键名，但只有 Slim 有这个独立按键。[预览](macro-07-playback.zh_CN.md)会标出当前执行路径上不可用的按键。
