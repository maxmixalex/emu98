# 5. 子过程定义与调用

```text
sub_def   ::= "SUB" name nl suite "END SUB" nl
call_stmt ::= "CALL" name
stop_stmt ::= "STOP"
```

## SUB

```text
SUB name
    statements
END SUB
```

在文件最外层定义一个无参数过程。执行主程序遇到定义时跳过整个块。定义可以写在调用之后。名称遵守[标识符规则](macro-01-source.zh_CN.md)，在整个文件内唯一。

## CALL

`CALL name`

保存下一行的位置，再进入同名过程。END SUB 恢复该位置。最多同时保留 16 个调用点。没有局部变量、参数列表或返回值。

**错误**　未定义的过程、重名定义、嵌套定义以及直接或间接递归都会在运行前报错。即使调用写在不会执行的 IF 块内，也要通过检查。

## STOP

`STOP`

结束整个宏，丢弃所有返回位置。若只需跳过当前过程的一部分，用 [IF](macro-04-branches.zh_CN.md#if) 包围那部分。主程序到达文件尾时也会正常结束。

## 示例与执行轨迹

在 RUN-MAT 的空白输入行重放。

```basic
CALL Enter
TAP EXE

SUB Enter
    IF Calc.IsOn THEN
        TAP 2
        TAP +
        TAP 3
    END IF
END SUB
```

开机时先执行第 1 行，进入 Enter，依次点按 2、+、3。END SUB 返回第 2 行，执行 EXE，结果为 5。若在第 8 行后加 STOP，最后的 EXE 就不会发送。关机时 IF 块会跳过，主程序仍发送 EXE。

[目录](macro.zh_CN.md)　[‹ 条件语句](macro-04-branches.zh_CN.md)　[完整文法与实现限制 ›](macro-06-grammar.zh_CN.md)
