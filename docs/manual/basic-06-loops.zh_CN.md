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

控制变量 var 取 A 到 Z 中的一个。执行 For 时先给它赋初值。省略 `Step increment` 时步长为 1。Next 更新控制变量，再决定是否继续。正步长越过上限时结束，负步长低于下限时结束。可取到的终点也会处理。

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

第一次显示 0。按 [[key:EXE]] 后显示 1。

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

## 逐项处理输入

求一组正数的平均值，以 0 表示输入结束。输入项数事先未知，循环条件由最近一次读入的值决定。

```basic
0→S:0→N
?→A
While A>0
S+A→S
N+1→N
?→A
WhileEnd
If N>0
Then S÷N◢
Else "NO DATA"
IfEnd
```

第一次输入 0 时，循环体不会执行。`If` 保证分母非零。依次输入 2、7、9、0 时，退出循环后 S 为 18，N 为 3。终止标记没有被计入平均值。

若改用 `Do` 和 `LpWhile`，应把读数操作放到循环体的开头。此时输入 0 的那一次仍会执行循环体中余下的语句，可以用 `A=0⇒Break` 在累加前退出。
