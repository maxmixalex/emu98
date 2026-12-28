# 2. 按键语句

```text
tap_stmt  ::= "TAP" key
hold_stmt ::= "HOLD" key ("," key)* "FOR" duration
```

## TAP

`TAP key`

向计算器的按键队列提交一次点按。每条 TAP 只有一个按键，程序负责松开。它没有显式持续时间。要让固件识别长按，请用 [HOLD](macro-02-keys.zh_CN.md#hold)。

`TAP SHIFT` 后接 `TAP MENU` 对应先按前缀键再按功能键。以下两种输入对应不同的键盘状态。

```basic
TAP SHIFT
TAP MENU
```

## HOLD

`HOLD key [, key …] FOR duration`

在同一时刻按下列出的键，到期一起释放。`FOR` 必填。按键顺序不表示先后，持续时间的范围是 1 ms 至 600 s。

```basic
HOLD SHIFT, MENU FOR 0.3s
```

**分隔符**　键名之间用半角逗号。`TAP ,` 点按逗号键。`HOLD SHIFT, , FOR 200ms` 的第一个逗号是分隔符，第二个是键名。

**错误**　同一组合内重复按键、键名未知、末尾多出分隔符或[时间](macro-03-time.zh_CN.md#wait)超出范围，均在发送第一个按键前报错。

## 按键名称

使用计算器的物理键名。电脑快捷键配置不改变这些名称。

| 键盘布局 | 名称 |
| --- | --- |
| 通用 | `F1` 至 `F6`，`0` 至 `9`，`SHIFT OPTN MENU AC/ON ALPHA EXIT DEL` |
| 通用 | `UP DOWN LEFT RIGHT + - * / . , SQUARE EXE` |
| 标准与 Slim | `VARS XTT LOG LN SIN COS TAN FRAC FD ( ) STORE ^ EXP NEG` |
| fx-FD10 Pro | `PROG DMS ANS SIDE_UP SIDE_DOWN SIDE_EXE` |

`XTT` 输入变量，`FD` 切换分数和小数，`NEG` 输入负号，`-` 输入减号。`AC/ON` 是一个键。

## 按键状态的变化

一次 TAP 提交一个完整的按键动作。HOLD 使列出的键在同一段时间内保持按下，时间到后一起释放。将组合键拆成几次 TAP 会改变键盘扫描能读到的组合。

[目录](macro.zh_CN.md)　[‹ 词法分析](macro-01-source.zh_CN.md)　[时间与等待语句 ›](macro-03-time.zh_CN.md)
