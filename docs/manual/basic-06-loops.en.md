# 6. Iteration

```text
for_stmt   ::= "For" start "→" variable "To" stop ["Step" step] sep suite sep "Next"
while_stmt ::= "While" test sep suite sep "WhileEnd"
do_stmt    ::= "Do" sep suite sep "LpWhile" test
break_stmt ::= "Break"
```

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

Exit the innermost loop. Resume after its Next, WhileEnd or LpWhile. An outer loop may continue. Break belongs inside a loop body. Use [Return](basic-08-calls.en.md) to leave a subprogram and Stop to end all calls.

```basic
For 1→I To 9
I²>20⇒Break
Next
I◢
```

The first match is I=5. Breaking skips Next, so the display shows 5.

[Table of contents](basic.en.md)　[‹ Conditional execution](basic-05-tests.en.md)　[Labels and transfers of control ›](basic-07-labels.en.md)
