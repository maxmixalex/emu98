# 2. 按条件执行和重复使用一段输入

## 只在开机时执行

```basic
IF Calc.IsOn THEN
    TAP MENU
    WAIT 0.5s
END IF
```

执行到 `IF` 时，Emu98 读取计算器的开机状态。开机时执行两条缩进的语句，关机时两条都跳过。缩进帮助识别这一组操作，实际界定范围的是 `THEN` 和 `END IF`。

## 把操作命名

在 RUN-MAT 中计算 `25×25`，同一对数字要输入两次。把输入 25 的两步写在文件末尾，取名 `Enter25`。

```basic
IF Calc.IsOn THEN
    CALL Enter25
    TAP *
    CALL Enter25
    TAP EXE
END IF

SUB Enter25
    TAP 2
    TAP 5
END SUB
```

第一次执行到 `END SUB` 时，下一步是按乘号。第二次则按 [[key:EXE]]，显示 625。主程序顺序读到 `SUB` 定义时跳过整个定义。改动定义中的任一数字，两次调用都会使用改后的值。
