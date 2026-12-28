# 4. 条件语句

```text
if_stmt     ::= "IF" condition "THEN" nl suite "END IF" nl
condition   ::= test ("AND" test)*
test        ::= "Calc.IsOn" | "Calc.Rom.Series" "<>" series
select_stmt ::= "SELECT CASE Calc.Rom.Series" nl case+ "END SELECT" nl
case        ::= "CASE" series nl suite
series      ::= '"G"' | '"GII"' | '"GIII"'
```

## 只读属性

| 名称 | 取值与求值时机 |
| --- | --- |
| `Calc.IsOn` | 执行 IF 时仿真机处于唤醒状态为真。无法据此判断当前菜单是否可用。 |
| `Calc.Rom.Series` | 从 ROM 取得 `"G"`、`"GII"` 或 `"GIII"`。SH3 和 SH4 的 GII 返回相同值。换皮肤不影响结果。 |

## IF

```text
IF test [AND test …] THEN
    statements
END IF
```

`test` 仅有两种形式，`Calc.IsOn` 和 `Calc.Rom.Series <> "系列"`。所有测试成立才执行块内语句，否则跳到 END IF 之后。AND 两侧用空白分隔。没有 ELSE、OR 或任意表达式求值。

```basic
IF Calc.Rom.Series <> "GII" AND Calc.Rom.Series <> "GIII" THEN
    STOP
END IF
IF Calc.IsOn THEN
    TAP MENU
END IF
```

第一个条件排除支持列表之外的系列。第二个条件在执行到该行时才读取电源状态。

## SELECT CASE

```basic
SELECT CASE Calc.Rom.Series
    CASE "GII"
        TAP 5
    CASE "GIII"
        TAP F1
END SELECT
TAP EXIT
```

只读取一次系列。每个 CASE 只列一个带双引号的系列名。匹配后只执行该分支，然后从 END SELECT 后继续。未匹配也从该处继续。

| 系列 | 发送的按键 |
| --- | --- |
| `G` | `EXIT` |
| `GII` | `5` → `EXIT` |
| `GIII` | `F1` → `EXIT` |

**错误**　至少要有一个 CASE。重复系列、CASE 之前出现操作、使用 CASE ELSE 或把系列写成机型名都会使整个文件无法重放。

## 系列选择规则

若没有匹配的 CASE，控制流转到 END SELECT 之后。一个分支执行完毕不会进入下一个分支。IF 中的系列比较仅支持不等关系。若只需匹配一个系列，可写一个 CASE。

```basic
SELECT CASE Calc.Rom.Series
    CASE "GIII"
        IF Calc.IsOn THEN
            TAP MENU
        END IF
END SELECT
```

[目录](macro.zh_CN.md)　[‹ 时间与等待语句](macro-03-time.zh_CN.md)　[子过程定义与调用 ›](macro-05-calls.zh_CN.md)
