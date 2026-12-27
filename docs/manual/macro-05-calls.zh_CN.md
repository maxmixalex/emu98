# 子过程与终止

| 语句 | 控制流 |
| --- | --- |
| **SUB** `name` | 在文件最外层声明无参数子过程，主程序跳过定义 |
| **CALL** `name` | 跳到指定过程的第一条指令 |
| **END SUB** | 返回调用点的下一行 |
| **STOP** | 立即终止整个宏，包括外层调用 |

定义可在调用之前或之后。一个过程可以调用另一个过程，最多嵌套 16 层。直接或间接递归均会在执行前报错。

## 示例　仅在开机时计算

在 RUN 或 RUN-MAT 的空白输入行重放。开机时输入并执行 `2+3`，关机时跳过调用。主程序到达文件尾自动结束。

```basic
IF Calc.IsOn THEN
    CALL Add
END IF

SUB Add
    TAP 2
    TAP +
    TAP 3
    TAP EXE
END SUB
```

若只希望跳过某个过程的部分操作，用 [IF](macro-04-branches.zh_CN.md) 包围这些操作。过程内的 STOP 也会终止主程序。

[目录](macro.zh_CN.md)　[‹ 条件与机型选择](macro-04-branches.zh_CN.md)　[录制、预览与排错 ›](macro-06-playback.zh_CN.md)
