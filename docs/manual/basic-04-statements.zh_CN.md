# 3. 简单语句

## 语句序列

```text
suite ::= statement (sep statement)*
sep   ::= newline | ":" | "◢"
```

除非执行了转移控制的语句，程序按书写顺序执行。换行和冒号分隔语句。`◢` 还会显示前一项的结果，暂停到按下 [[key:EXE]]。引号内的字符属于字符串。

```basic
3->A:A+1->A
A◢
A²◢
```

第一行包含两条语句。第一次停下时屏幕显示 4，再继续才会显示 16。

## 赋值

```text
assignment ::= expression "->" target
target     ::= variable | range | list | matrix | element | string_variable
```

先计算左边的表达式，再把结果写入能保存该类值的目标。`A+1->A` 使用 A 原有的值，`0->A~D` 给 A 到 D 的每个变量赋 0。`A=1` 是比较表达式，没有赋值效果。

要交换两个值，需要保留第一次赋值将要覆盖的值。

```basic
A->T
B->A
T->B
```

## 条件执行

```text
guard ::= expression "=>" statement
```

条件为真时执行箭头后的语句。为假时跳至下一个分隔符之后。下面的 B 总会增加 1。若要让两条赋值都受同一条件约束，应使用 [If](basic-05-tests.zh_CN.md)。

```basic
-2->A:0->B
A<0=>0->A:B+1->B
A<0=>9->A:B+1->B
B◢
```

第一处比较为真，A 变为 0。第二处比较为假，A 保持为 0，最后显示 2。
