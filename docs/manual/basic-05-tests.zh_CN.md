# 4. 分支语句

## If、Then 和 Else

```text
if_stmt ::= "If" expression sep "Then" suite
            [sep "Else" suite] sep "IfEnd"
```

进入 `If` 时计算一次条件。若为真，执行 `Then` 后的一组语句。若为假，执行 `Else` 后的一组语句。没有 `Else` 时，条件为假就从 `IfEnd` 之后继续。

```basic
?->A
?->B
If A>B
Then A->T
B->A
T->B
IfEnd
B-A◢
```

若 A 大于 B，就交换它们。即使第二条赋值使 `A>B` 不再成立，第三条仍会执行。结束时 B 是两数中的较大者，差总是非负。

## 嵌套

每条 `If` 都由自己的 `IfEnd` 结束。内层选择只在进入相应外层分支后才求值。

```basic
?->A
If A=0
Then "ZERO"
Else If A>0
Then "POSITIVE"
Else "NEGATIVE"
IfEnd
IfEnd
```

把有定义域限制的表达式放在适用的分支中。例如求倒数时，先处理零输入。

```basic
?->A
If A=0
Then "UNDEFINED"
Else 1÷A◢
IfEnd
```

## 条件的范围与求值时机

```basic
?->X
If X≠0
Then 1÷X->Y
Y²◢
Else "ZERO"◢
IfEnd
```

`Then` 到 `Else` 之间的两条语句依次执行，或者都跳过。这里对 X 先做一次检查，就能保证只在 X 非零时求倒数，且只有算出新值时才访问 Y。把第一行分支改成 `X≠0=>1÷X->Y` 并把 `Y²◢` 放在下一行，会使输入 0 的那次运行读到 Y 的旧值。

选择多种情况时，可以在 `Else` 中再写一个 `If`。若希望各个判断都根据相同的输入作出，须在任何分支改变变量前保存输入。将两个独立的 `If` 依次写下，第二个判断会看到第一个分支已经作出的修改。
