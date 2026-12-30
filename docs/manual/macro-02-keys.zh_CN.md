# 键盘输入与等待

## TAP

`TAP key` 按下并松开一个键。连续的点按按源文件次序处理，重复的键也分别处理。要使用 [[key:MENU]] 上方的功能，先点按 [[key:SHIFT]] 再点按 [[key:MENU]]。

```basic
TAP SHIFT
TAP MENU
```

## HOLD

`HOLD key [, key …] FOR duration` 同时按住一组键，到期一起松开。同一条语句中的各个键必须不同。把两个键分写在两条语句中，按下的时间就不会重合。

```basic
HOLD UP, RIGHT FOR 200ms
HOLD RIGHT FOR 100ms
```

逗号本身也可以是键名。`HOLD SHIFT, , FOR 100ms` 中第一个逗号分隔两个键名，第二个表示逗号键。

## WAIT

`WAIT duration` 让计算器继续运行，延后下一条指令。时间以仿真时钟为准。暂停会暂停等待，提高仿真速度则缩短电脑上经过的时间。`WAIT 0ms` 不引入延迟。

```basic
HOLD RIGHT FOR 300ms
WAIT 0.2s
TAP EXE
```

此处从松开 [[key:RIGHT]] 时起再等 200 毫秒。预览中的时间依次为 0、300 和 500。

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
