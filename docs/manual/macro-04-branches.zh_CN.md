# 4. 条件语句

一份宏可以有几条执行路径。`IF` 根据一个条件决定是否执行一组语句，`SELECT CASE` 按 ROM 系列选出一组语句。条件可以嵌套，块的范围由对应的 `END` 行决定。

## 计算器属性

`Calc` 提供两个只读属性。实际重放在执行到条件语句时读取属性。预览使用生成预览时的状态，详见[预览与重放](macro-07-playback.zh_CN.md)。

| 属性 | 含义 |
| --- | --- |
| `Calc.IsOn` | 液晶显示已启用且计算器没有进入深度待机时为真 |
| `Calc.Rom.Series` | 当前 ROM 所属的系列，取值为 `"G"`、`"GII"` 或 `"GIII"` |

第一代 fx-9860G 和 [[model:fx-9860G Slim]] 属于 `"G"`。采用 SH3 和 SH4 的 GII 机型都属于 `"GII"`。因此，更改皮肤或键盘快捷键不会改变这个属性。系列值也不足以区分 Slim 与同系列的竖式机型。

`Calc.IsOn` 反映电源状态。计算器正在绘图、等待输入或显示主菜单时，这个属性都可能为真。要给一个费时的操作留出时间，请在相应位置使用 [`WAIT`](macro-03-time.zh_CN.md#wait)。

## IF

```text
IF test [AND test …] THEN
    statements
END IF
```

当所有测试都为真时，执行 `THEN` 之后的语句。只要有一个测试为假，就跳过整个块。两条路径都在 `END IF` 后继续。`THEN` 必须写在条件所在行的末尾。

测试可以直接写 `Calc.IsOn`，也可以用 `<>` 判断 ROM 系列是否与指定的系列不同。用 `AND` 连接测试时，关键字两边必须留出空白。下例只在开机且 ROM 不属于第一代时打开主菜单。

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

`IF` 没有 `ELSE` 分支，也不接受 `=`、`OR` 或任意算术表达式。若要求只在特定系列执行，可以只写一个 `CASE`。

## SELECT CASE

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 2
    CASE "GIII"
        TAP 3
END SELECT
TAP 0
```

执行 `SELECT CASE` 时读取一次系列值。匹配成功后执行相应的 `CASE`，到下一个 `CASE` 或 `END SELECT` 为止，然后转到整个选择语句之后。没有匹配项时直接跳过全部分支。

在 RUN-MAT 的空白行执行上例，GII 上会输入 `20`，GIII 上会输入 `30`，第一代机型上只输入 `0`。最后一行是三个系列共有的操作。

一个选择语句至少要有一个 `CASE`。每个 `CASE` 后跟一个带双引号的系列值。同一个选择语句内不能重复列出同一系列，也没有 `CASE ELSE`。在首个 `CASE` 之前只能写空行和注释。

## 组合条件和选择

把所有机型共有的条件放在外层，系列特有的部分放在相应的分支中。下例在开机时输入一位系列编号，最后按 [[key:EXE]]。关机时，连同最后的点按在内，整个 `IF` 块都会跳过。

```basic
IF Calc.IsOn THEN
    SELECT CASE Calc.Rom.Series
        CASE "G"
            TAP 1
        CASE "GII"
            TAP 2
        CASE "GIII"
            TAP 3
    END SELECT
    TAP EXE
END IF
```

若把 `TAP EXE` 移到 `END IF` 后面，无论电源状态如何，宏都会提交这个按键。调整代码时，移动结束行会改变哪些语句受条件控制，单独改变缩进不会。
