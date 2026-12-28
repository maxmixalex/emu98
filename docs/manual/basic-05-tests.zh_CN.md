# 5. 条件执行

```text
guard   ::= expression "⇒" statement
if_stmt ::= "If" expression sep "Then" suite [sep "Else" suite] sep "IfEnd"
```

## 条件的值

比较运算 `=`、`≠`、`<`、`>`、`≤`、`≥` 成立时返回 1，否则返回 0。作为条件时，0 为假，其他数为真。等号只做比较。

| 表达式 | 成立条件 |
| --- | --- |
| `Not (A=0)` | A 非零 |
| `(A>0) And (B>0)` | 两项都为真 |
| `(A=0) Or (B=0)` | 至少一项为真 |
| `(A=0) Xor (B=0)` | 恰有一项为真 |

And 优先于 Or 和 Xor。混合运算时用括号标明分组。

## 条件 ⇒ 单条语句

条件为假时仅跳过下一条语句。`A<0⇒0→A:B+1→B` 中，B 每次都加一。

## If 条件块

If 后写条件。Then 开始真分支，可选的 Else 开始假分支。每个 If 都要用独立的 IfEnd 结束。

```basic
?→A
If A≥0
Then √A→B
Else √(-A)→B
IfEnd
B◢
```

输入 −9 时执行 Else，B 得 3。

## If

```text
If condition
Then
    true-statements
Else
    false-statements
IfEnd
```

**执行规则**　先求一次 condition。结果非零进入 Then，结果为零进入 Else。Else 和其后的语句可以一起省略。每个内层 If 先由自己的 IfEnd 闭合。控制流在匹配的 IfEnd 后汇合。

**边界**　`A=0⇒1→A:2→B` 总是改写 B。要让赋值同时受条件控制，将两句放在同一个 Then 块中。参见[分隔符](basic-04-statements.zh_CN.md)。

[目录](basic.zh_CN.md)　[‹ 语句与求值顺序](basic-04-statements.zh_CN.md)　[循环语句 ›](basic-06-loops.zh_CN.md)
