# 在不同系列上重放同一个宏

## 分开共同步骤和不同按键

假设要在 RUN-MAT 中按机型输入 101、201 或 301。只把有差别的第一位放在 `CASE` 中，后两位和确认键留在选择语句之外。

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
    CALL Finish
END IF

SUB Finish
    TAP 0
    TAP 1
    TAP EXE
END SUB
```

## 检查分支的结束位置

关机时，外层 `IF` 使整段操作都被跳过。如果把 `CALL Finish` 移到 `END IF` 后面，关机时也会发送最后三个键。同样，若删去第一代的 `CASE`，第一代机型在开机时就只会收到 `01` 和确认键。

实际菜单的项目编号可能随系列而变。可以把不同的菜单选择写入各个分支，共同的后续步骤仍放在 `END SELECT` 之后。
