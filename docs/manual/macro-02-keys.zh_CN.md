# TAP、HOLD 与按键表

| 写法 | 效果 |
| --- | --- |
| **TAP** `key` | 排队点按一个键，随后自动松开 |
| **HOLD** `key[, key…] FOR duration` | 同时按住所有列出的键，计时结束后一起松开 |

按键名指计算器上的物理键，与电脑快捷键无关。组合键用半角逗号分隔，同一个按键只能出现一次。时间单位见 [WAIT](macro-03-time.zh_CN.md)。

```basic
TAP MENU
WAIT 500ms
HOLD RIGHT FOR 300ms
```

逗号也可以是按键。单独点按写作 `TAP ,`。在 `HOLD SHIFT, , FOR 200ms` 中，第一个逗号分隔按键，第二个逗号代表逗号键。

## 按键名称

| 键盘 | 可用名称 |
| --- | --- |
| 通用 | `F1` 至 `F6`，`0` 至 `9`，`SHIFT OPTN MENU AC/ON ALPHA EXIT DEL` |
| 通用 | `UP DOWN LEFT RIGHT + - * / . , SQUARE EXE` |
| 标准与 Slim | `VARS XTT LOG LN SIN COS TAN FRAC FD ( ) STORE ^ EXP NEG` |
| fx-FD10 Pro | `PROG DMS ANS SIDE_UP SIDE_DOWN SIDE_EXE` |

`XTT` 是变量键，`FD` 切换分数与小数，`NEG` 输入负号，`-` 输入减号。带斜杠的 `AC/ON` 代表一个键。

[目录](macro.zh_CN.md)　[‹ 文件与词法](macro-01-source.zh_CN.md)　[WAIT 与仿真时间 ›](macro-03-time.zh_CN.md)
