# 4. Conditional statements

## If, Then and Else

```text
if_stmt ::= "If" expression sep "Then" suite
            [sep "Else" suite] sep "IfEnd"
```

The condition is evaluated once on entry. A true condition selects the suite after `Then` and a false one selects the suite after `Else`. When `Else` is omitted and the test fails, execution continues after `IfEnd`.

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

The variables are exchanged if A exceeds B. Even if the second assignment makes `A>B` false, the third still executes. On exit B holds the larger value and the difference is nonnegative.

## Nesting

Each `If` has its own `IfEnd`. An inner selection is evaluated only on entering the enclosing branch.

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

Put an expression with a restricted domain in the appropriate branch. For example, handle a zero input before taking a reciprocal.

```basic
?->A
If A=0
Then "UNDEFINED"
Else 1÷A◢
IfEnd
```

## Extent and timing of a condition

```basic
?->X
If X≠0
Then 1÷X->Y
Y²◢
Else "ZERO"◢
IfEnd
```

The two statements between `Then` and `Else` run in sequence or are both skipped. A single comparison ensures that the reciprocal is evaluated only for a nonzero X and that Y is read only after receiving a new value. Replacing the block by `X≠0=>1÷X->Y` followed by `Y²◢` would use the previous Y when the input was zero.

A further `If` inside `Else` provides another alternative. Save the original input before changing it if later tests must use the same reading. Two independent `If` statements execute in sequence, so the second sees changes made by the first.
