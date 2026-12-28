# 6. 循环语句

```text
for_stmt   ::= "For" start "→" variable "To" stop ["Step" step] sep suite sep "Next"
while_stmt ::= "While" test sep suite sep "WhileEnd"
do_stmt    ::= "Do" sep suite sep "LpWhile" test
break_stmt ::= "Break"
```

## For

```text
For start→var To limit Step increment
    statements
Next
```

给数值变量 var 赋初值。省略 `Step increment` 时步长为 1。Next 更新控制变量，再决定是否继续。正步长越过上限时结束，负步长低于下限时结束。可取到的终点也会处理。

```basic
0→S
For 10→I To 2 Step -2
S+I→S
Next
S◢
```

I 依次取 10、8、6、4、2，输出 30。若改为 `To 3`，最后一次取 4，输出 28。步长为零或循环体反复重设 I 都可能使循环无法结束。

## While

`While condition` … `WhileEnd`

进入前检查条件。为零时直接跳过循环体。WhileEnd 回到条件处。适合处理可能为空的输入。

## Do

`Do` … `LpWhile condition`

先执行一次，再测试。条件非零则再次执行。下例用相同初值和条件展示两种循环的差别。

```basic
0→A
While A<0
A+1→A
WhileEnd
A◢
Do
A+1→A
LpWhile A<0
A◢
```

第一次显示 0。按 EXE 后显示 1。

## Break

`Break`

退出最内层循环，在配对的 Next、WhileEnd 或 LpWhile 后继续。外层循环仍可执行。Break 需要处在循环体内。返回调用者用 [Return](basic-08-calls.zh_CN.md)，结束所有调用用 Stop。

```basic
For 1→I To 9
I²>20⇒Break
Next
I◢
```

首次满足条件的是 I=5。此次跳出不经过 Next，故显示 5。

[目录](basic.zh_CN.md)　[‹ 条件执行](basic-05-tests.zh_CN.md)　[标签与控制转移 ›](basic-07-labels.zh_CN.md)
