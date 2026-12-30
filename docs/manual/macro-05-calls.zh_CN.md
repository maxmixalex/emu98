# 5. 子过程与宏的结束

需要反复输入相同的一段内容时，可以给这段操作取一个名字，写成子过程。每次调用执行同一份定义，返回后从调用处的下一行继续。

在 RUN-MAT 的空白输入行计算 `12 × 12`，可以把输入两位数的操作写成一个子过程。

```basic
CALL Enter12
TAP *
CALL Enter12
TAP EXE

SUB Enter12
    TAP 1
    TAP 2
END SUB
```

第一次执行 `END SUB`，控制返回到 `TAP *`。第二次返回到 `TAP EXE`。计算器显示 `144`。此后主程序遇到 `SUB Enter12`，跳过整个定义并到达文件末尾。因此，计算结果后面不会多出一次 `12`。

## SUB

```text
SUB name
    statements
END SUB
```

`SUB` 在当前文件中定义一个无参数子过程。定义只能出现在最外层，可以放在第一次调用之前或之后。名称遵守[词法规则](macro-01-source.zh_CN.md)，在整个文件内有效。每个名称只能定义一次。没有跨文件调用，也没有形参、局部变量或返回值。

子过程可以包含按键语句、等待、条件以及对其他子过程的调用。要使一个过程只在某个系列上执行，把 `CALL` 放在相应的 [`CASE`](macro-04-branches.zh_CN.md#select-case) 中，`SUB` 定义仍留在最外层。

## CALL

`CALL name`

执行 `CALL` 时，解释器记下下一条语句的位置，转入指定子过程的第一行。到达 `END SUB` 时，解释器取回最近保存的位置并继续执行。连续调用同一过程任意多次只需一个返回位置。一个过程调用另一个过程时，才会同时占用多个位置。

```basic
CALL Product
TAP EXE

SUB Product
    CALL Factor
    TAP *
    CALL Factor
END SUB

SUB Factor
    TAP 6
END SUB
```

这里最深的调用路径是主程序、`Product`、`Factor`，同时保存两个返回位置。实现最多允许 16 层调用。直接递归和间接递归都不允许。未定义的名称、重复定义和循环调用在重放开始前就会报告，即使它们位于未选中的条件分支中。

## STOP

`STOP`

立即结束整个宏。无论执行了多少层 `CALL`，都不会再返回调用者。要结束子过程并让调用者继续，安排控制流到达 `END SUB` 即可。

```basic
CALL CheckSeries
TAP MENU

SUB CheckSeries
    IF Calc.Rom.Series <> "GIII" THEN
        STOP
    END IF
END SUB
```

在 GIII 上，`CheckSeries` 到达 `END SUB`，主程序继续点按 [[key:MENU]]。在其他系列上，`STOP` 直接结束重放。这种写法适合把若干个宏共有的前置条件集中在一个过程内。若只需执行一组机型专用的操作，单个 `CASE` 通常更简明。
