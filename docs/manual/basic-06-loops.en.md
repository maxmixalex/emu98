# 5. Repetition statements

## For and Next

```text
for_stmt ::= "For" start "->" variable "To" limit ["Step" step] sep suite sep "Next"
```

The control variable is one of A through Z. `For` establishes its initial value and `Next` adds the step, which defaults to 1. A positive step ends the loop above the limit and a negative one below it. A visit exactly at the limit is included.

```basic
0->S
For 9->I To 1 Step -2
S+I->S
Next
S◢
```

I takes the values 9, 7, 5, 3 and 1, giving a sum of 25. A limit of 2 would end the loop after 3.

## While and Do

```text
while_stmt ::= "While" test sep suite sep "WhileEnd"
do_stmt    ::= "Do" sep suite sep "LpWhile" test
```

`While` tests before entry and may skip the body entirely. `Do` tests after the body, which therefore executes at least once. In both forms a true condition means continue.

```basic
1->N
While N<1
2×N->N
WhileEnd
N◢
Do
2×N->N
LpWhile N<1
N◢
```

The displays are 1 and 2. The first form suits a loop over remaining items. The second is useful when a value must be read before deciding whether to ask again.

## Break

`Break` immediately terminates the innermost loop. In a search for the smallest positive integer satisfying `I²>50`, stop at the first match. `Next` has yet to increment I, so the display is 8.

```basic
For 1->I To 10
I²>50=>Break
Next
I◢
```
