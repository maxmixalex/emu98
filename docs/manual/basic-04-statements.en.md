# 3. Simple statements

## Statement sequences

```text
suite ::= statement (sep statement)*
sep   ::= newline | ":" | "◢"
```

Statements execute in source order unless a statement transfers control. Newlines and colons separate statements. The separator `◢` also displays the preceding result and waits for [[key:EXE]]. Characters inside quotes belong to the string.

```basic
3->A:A+1->A
A◢
A²◢
```

The first line contains two statements. The first pause shows 4. Continuing displays 16.

## Assignment

```text
assignment ::= expression "->" target
target     ::= variable | range | list | matrix | element | string_variable
```

The left expression is evaluated before the result is stored in a compatible target. `A+1->A` reads the old value of A. `0->A~D` assigns 0 to each variable from A through D. The comparison `A=1` leaves A unchanged.

To exchange two values, save the one that the first assignment would overwrite.

```basic
A->T
B->A
T->B
```

## Conditional execution

```text
guard ::= expression "=>" statement
```

When the condition is true, the statement following the arrow executes. Otherwise control passes beyond the next separator. In the example B always increases by 1. To guard both assignments with the same condition use [If](basic-05-tests.en.md).

```basic
-2->A:0->B
A<0=>0->A:B+1->B
A<0=>9->A:B+1->B
B◢
```

The first test succeeds and sets A to 0. The second fails, leaving A at 0. The final display is 2.
