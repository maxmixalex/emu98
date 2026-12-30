# 3. 条件与分支

## 计算器属性

`Calc.IsOn` 在液晶显示已启用并且计算器未进入深度待机时为真。`Calc.Rom.Series` 给出 ROM 所属系列。第一代 fx-9860G 和 [[model:fx-9860G Slim]] 均属 `"G"`，SH3 和 SH4 的 GII 都属 `"GII"`。系列无法区分同一代中的不同键盘布局。

重放时读取当前计算器的状态，测试时读取隔离副本当时的状态。前一条语句完成后，下一次判定可能得到不同的开机状态。

## IF

```text
if_stmt   ::= "IF" condition "THEN" nl suite "END IF" nl
condition ::= test ("AND" test)*
test      ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
```

`THEN` 结束条件行。所有测试均成立时执行块内语句，否则转到 `END IF` 的下一行。`<>` 表示不等于。

```basic
IF Calc.IsOn AND Calc.Rom.Series <> "G" THEN
    TAP MENU
END IF
```

## SELECT CASE

```text
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl case+ "END SELECT" nl
case        ::= "CASE" series nl suite
```

读一次系列值，只执行匹配的分支，随后转到 `END SELECT` 之后。至少要有一个 `CASE`。同一系列不能重复，未列出的系列跳过整个选择语句。

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 2
    CASE "GIII"
        TAP 3
END SELECT
TAP 0
```

在空白输入行执行，GII 输入 20，GIII 输入 30，第一代机型只输入 0。
