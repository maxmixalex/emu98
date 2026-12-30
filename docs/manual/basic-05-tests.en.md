# 5. Conditional execution

A condition determines whether to execute a statement or a group of statements. Comparisons produce numbers, so a program can store the result of a comparison or use it in another expression.

## Truth values

The comparisons `=`, `≠`, `<`, `>`, `≤` and `≥` yield 1 for true and 0 for false. In a numeric condition zero is false and every other value is true. `A=3` compares two values. To change A, write `3→A`.

| Expression | True when |
| --- | --- |
| `Not (A=0)` | A is nonzero |
| `(A≥0) And (A≤1)` | A lies in the closed interval [0, 1] |
| `(A<0) Or (A>1)` | A lies outside that interval |
| `(A=0) Xor (B=0)` | Exactly one of A and B is zero |

## Guarding one statement

```text
guard ::= expression "⇒" statement
```

`A<0⇒0→A:B+1→B` replaces a negative A with zero. B increases by one in either case, since the colon ends the guarded statement. A newline or display separator also ends it.

## If

```text
if_stmt ::= "If" expression sep "Then" suite [sep "Else" suite] sep "IfEnd"
```

The expression after `If` is evaluated once on entry. A true result selects the `Then` branch and a false result selects the `Else` branch. When `Else` is omitted a false result continues after `IfEnd`. Each nested `If` has its own `IfEnd`.

This program puts the smaller input in A and the larger in B. The three assignments needed for the exchange belong to the same branch.

```basic
?→A
?→B
If A>B
Then A→T
B→A
T→B
IfEnd
A◢
B◢
```

## Evaluating an expression only in its domain

```basic
?→A
If A=0
Then "UNDEFINED"
Else 1÷A◢
IfEnd
```

When A is zero the reciprocal is never evaluated. Placing the division inside `Else` expresses the precondition for that calculation. The same construction can check an index before reading a [list element](basic-10-arrays.en.md).
