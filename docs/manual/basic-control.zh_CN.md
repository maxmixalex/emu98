# 分支和循环

以下语法用冒号表示语句边界，也可以分行输入。条件为数值表达式，0 为假，其余值为真。示例分别独立运行。

## If

`If condition:Then body[:Else alternative]:IfEnd`　语句，无返回值　fx-9860GII / fx-9860GIII

条件为真时进入 Then 分支，否则进入 Else 分支。省去 Else 时，假分支直接到 IfEnd 后。每个 If 都要有对应的 Then 和 IfEnd。

```basic
4->A:If A>0:Then A²◢IfEnd
```

## Then

`Then statement`　控制结构标记　fx-9860GII / fx-9860GIII

标记当前 If 的真分支。首条语句可与 Then 同行。缺少前导 If 或把 Then 写在 Else 后均破坏块结构。

```basic
If 3>2:Then "YES":IfEnd
```

## Else

`Else statement`　控制结构标记　fx-9860GII / fx-9860GIII

在假分支执行一组语句。若真分支已执行，则跳过这一组。同一 If 内只能有一个同层 Else。

```basic
0->A:If A:Then "Y":Else "N":IfEnd
```

## IfEnd

`IfEnd`　控制结构标记　fx-9860GII / fx-9860GIII

结束最近一层尚未闭合的 If。两条分支在下一条语句汇合。单独使用时缺少对应的 If。

```basic
If 1:Then 2->B:IfEnd:B+3◢
```

## For

`For start->V To end [Step delta]:body:Next`　语句，无返回值　fx-9860GII / fx-9860GIII

把初值写入数值变量 V，按步长迭代。上限可以取到。步长缺省为 1。缺少 To 或配对的 Next 时循环不完整。

```basic
0->S:For 1->I To 4:S+I->S:Next:S◢
```

## To

`For start->V To end`　控制结构标记　fx-9860GII / fx-9860GIII

指定循环终值。终值是数值表达式，不是循环次数。只可在 For 首部的赋值之后使用。

```basic
For 4->I To 6:I◢Next
```

## Step

`For start->V To end Step delta`　控制结构标记　fx-9860GII / fx-9860GIII

指定每次迭代时加到计数变量上的数。倒序时取负值。步长为 0 无法让计数器越过边界。

```basic
For 5->I To 1 Step -2:I◢Next
```

## Next

`Next`　控制结构标记　fx-9860GII / fx-9860GIII

更新最内层 For 的计数变量。新值未越过终值时返回循环体，否则退出。不能用 Next 结束 While 或 Do。

```basic
For 1->I To 2:I²◢Next
```

## While

`While condition:body:WhileEnd`　语句，无返回值　fx-9860GII / fx-9860GIII

进入循环前先计算条件。初次即为假时一次也不执行。缺少 WhileEnd 时无法确定循环边界。

```basic
3->N:While N>0:N◢N-1->N:WhileEnd
```

## WhileEnd

`WhileEnd`　控制结构标记　fx-9860GII / fx-9860GIII

回到对应的 While 重新计算条件。没有参数。不能用在 Do 循环末尾。

```basic
1->A:While A<8:A*2->A:WhileEnd:A◢
```

## Do

`Do:body:LpWhile condition`　语句，无返回值　fx-9860GII / fx-9860GIII

先进入循环体，至少执行一次。循环末尾必须有 LpWhile 和条件。

```basic
0->N:Do:N+1->N:LpWhile N<3:N◢
```

## LpWhile

`LpWhile condition`　控制结构标记　fx-9860GII / fx-9860GIII

条件为真时回到对应的 Do，条件为假时退出。条件不能省略。

```basic
Do:"N"?->N:LpWhile N<0:N◢
```

## Break

`Break`　语句，无返回值　fx-9860GII / fx-9860GIII

退出最内层的 `For`、`Do` 或 `While` 循环，转到该循环的结束标记之后。已修改的变量保留当前值。只能在循环体内使用，无层数参数。

```basic
For 1->I To 9:I=3=>Break:Next:I◢
```
