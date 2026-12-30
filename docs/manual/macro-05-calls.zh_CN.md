# 4. 子过程与终止

## SUB 和 CALL

```text
sub_def ::= "SUB" name nl suite "END SUB" nl
call    ::= "CALL" name
```

`SUB` 只能在文件顶层定义，每个名字只能定义一次。`CALL` 可以写在定义之前。调用时记下下一条语句的位置，转入过程体。`END SUB` 取回最近保存的位置。过程没有参数，也不返回值。

```basic
CALL Twice
TAP EXE

SUB Twice
    CALL Number
    TAP +
    CALL Number
END SUB

SUB Number
    TAP 6
END SUB
```

在 `Number` 内，同时保存着两个返回位置。两次调用 `Number` 先后完成，所需的最大深度仍是 2。直接或间接调用自身均为错误。

## STOP

`STOP` 结束整个程序，包括所有尚未返回的调用。要使调用方继续执行，应让程序到达 `END SUB`。

```basic
CALL RequireGIII
TAP MENU
SUB RequireGIII
    IF Calc.Rom.Series <> "GIII" THEN
        STOP
    END IF
END SUB
```

只有 GIII 会从过程返回并点按 [[key:MENU]]。在测试中使用 `STOP` 时，已经执行的断言仍然计入测试结果。
