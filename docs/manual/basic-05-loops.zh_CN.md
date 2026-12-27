# 循环与中断

## For … To … Step … Next

`For start→I To end Step step` 先给 I 赋初值。Next 将步长加到 I 上，再检查是否越过终点。省略 Step 时步长为 1。递减时用负步长。避免零步长或在循环体内改写 I。

```basic
0→S
For 10→I To 2 Step -2
S+I→S
Next
S◢
```

I 依次为 10、8、6、4、2。终点恰好被取到，结果为 30。

## 条件循环

| 开始 | 结束 | 首次判断 |
| --- | --- | --- |
| `While A<3` | `WhileEnd` | 进入前，可能执行零次 |
| `Do` | `LpWhile A>0` | 执行后，至少一次 |

```basic
0→A
While A<3
A+1→A
WhileEnd
Do
A-1→A
LpWhile A>0
A◢
```

第一个循环把 A 增到 3，第二个减到 0。两种循环都在条件为真时继续。

## Break

退出最内层 For、While 或 Do，接着执行结束命令后的语句。结束整个程序用 [Stop](basic-07-calls.zh_CN.md)。

[目录](basic.zh_CN.md)　[‹ 比较与条件分支](basic-04-tests.zh_CN.md)　[标签、计数与菜单 ›](basic-06-labels.zh_CN.md)
