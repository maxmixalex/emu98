# Loops and early exit

## For

```text
For start→var To limit Step increment
    statements
Next
```

Assign start to a numeric variable. Omitting `Step increment` selects 1. Next updates the variable before testing whether to continue. A positive step ends above the limit, a negative step below it. A reachable endpoint participates in the loop.

```basic
0→S
For 10→I To 2 Step -2
S+I→S
Next
S◢
```

I visits 10, 8, 6, 4 and 2. The result is 30. With `To 3` the last term is 4 and the result is 28. A zero step or repeated reset of I can prevent termination.

## While

`While condition` … `WhileEnd`

Test before entry. Zero skips the body. WhileEnd returns to the test. This form handles input that may be empty.

## Do

`Do` … `LpWhile condition`

Execute once before testing. Repeat while the condition is nonzero. Compare these two loops for the same initial value and condition.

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

The first display shows 0. Press EXE to see 1.

## Break

`Break`

Exit the innermost loop. Resume after its Next, WhileEnd or LpWhile. An outer loop may continue. Break belongs inside a loop body. Use [Return](basic-07-calls.en.md) to leave a subprogram and Stop to end all calls.

```basic
For 1→I To 9
I²>20⇒Break
Next
I◢
```

The first match is I=5. Breaking skips Next, so the display shows 5.

[Contents](basic.en.md)　[‹ Tests and branches](basic-04-tests.en.md)　[Labels and menus ›](basic-06-labels.en.md)
