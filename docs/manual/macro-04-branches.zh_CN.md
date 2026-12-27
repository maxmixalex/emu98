# 条件与机型选择

## 只读属性

| 属性 | 类型与取值 |
| --- | --- |
| **Calc.IsOn** | 布尔值。显示已开启且处理器未进入深度待机时为真 |
| **Calc.Rom.Series** | 字符串。按 ROM 系列返回 `"G"`、`"GII"` 或 `"GIII"` |

属性不加括号。首代 fx-9860G 对应 `"G"`。GII 的 SH3 和 SH4 型号都返回 `"GII"`。更换皮肤不改变属性值。

## IF 与 AND

**IF** 在运行至该行时读取状态。条件只允许 `Calc.IsOn` 和 `Calc.Rom.Series <> "系列"`，可用 **AND** 连接。所有条件都为真才执行块内指令。**THEN** 写在行末，**END IF** 独占一行。

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

## SELECT CASE

**SELECT CASE** 读取一次系列，执行匹配的 **CASE**，再从 **END SELECT** 后继续。至少需要一个分支。每个分支只写一个系列，不允许重复。没有匹配项时跳过整块。

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 5
    CASE "GIII"
        TAP F1
END SELECT
```

[目录](macro.zh_CN.md)　[‹ WAIT 与仿真时间](macro-03-time.zh_CN.md)　[子过程与终止 ›](macro-05-calls.zh_CN.md)
