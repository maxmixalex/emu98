# 5. 循环语句

## For 与 Next

```text
for_stmt ::= "For" start "->" variable "To" limit ["Step" step] sep suite sep "Next"
```

控制变量取 A 到 Z 中的一个。`For` 给它赋初值，`Next` 按步长更新它。缺省步长为 1。步长为正时超过终值便退出，为负时低于终值便退出。若恰好取到终值，该次仍执行循环体。

```basic
0->S
For 9->I To 1 Step -2
S+I->S
Next
S◢
```

I 依次为 9、7、5、3、1，总和为 25。把终值改为 2，就会在处理完 3 后退出。

## While 与 Do

```text
while_stmt ::= "While" test sep suite sep "WhileEnd"
do_stmt    ::= "Do" sep suite sep "LpWhile" test
```

`While` 在进入循环体之前检查条件，所以循环体可能一次也不执行。`Do` 在循环体之后检查，因此至少执行一次。两者的条件都表示是否继续。

```basic
1->N
While N<1
2×N->N
WhileEnd
N◢
Do
2×N->N
LpWhile N<1
N◢
```

两次显示的值分别为 1 和 2。前一循环适用于处理剩余的项目，后一循环常用来读入一个值，检查后再决定是否需要重输。

## Break

`Break` 立即结束最内层循环。求满足 `I²>50` 的最小正整数时，一旦找到就可以退出。此时 `Next` 尚未更新 I，显示的就是 8。

```basic
For 1->I To 10
I²>50=>Break
Next
I◢
```

## 嵌套与循环后的状态

```basic
0->N
For 1->I To 3
For 1->J To 4
J>I=>Break
N+1->N
Next
Next
N◢
```

外层每执行一次，内层就重新把 J 置为 1。I 为 1、2、3 时，N 分别增加 1、2、3，因而最终显示 6。每次执行 `Break` 都直接去往内层 `Next` 后面的语句，也就是外层 `Next`。这时更新的是 I。

循环控制变量与同名的普通变量共用存储空间。若循环体调用另一个程序，再由该程序把 I 用作计数器，回到调用处时原来的 I 已经改变。为每层循环和调用约定不同的变量，可以避免这类相互干扰。
