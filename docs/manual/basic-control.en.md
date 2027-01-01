# Branches and loops

Colons separate statements in the syntax below. A line break can also separate statements. A condition is a numeric expression. Zero is false and every other value is true. Run the examples separately.

## If

`If condition:Then body[:Else alternative]:IfEnd`　Statement, no return value　fx-9860GII / fx-9860GIII

Enter the Then branch on a true condition and the Else branch otherwise. Without Else, a false condition skips to the statement following IfEnd. Each If needs a Then and an IfEnd.

```basic
4->A:If A>0:Then A²◢IfEnd
```

## Then

`Then statement`　Control flow marker　fx-9860GII / fx-9860GIII

Begin the true branch. Its first statement can follow Then on the same line. Then requires an open If and must precede Else.

```basic
If 3>2:Then "YES":IfEnd
```

## Else

`Else statement`　Control flow marker　fx-9860GII / fx-9860GIII

Start the alternative branch. A completed true branch skips this group. A single If permits only one Else at its own level.

```basic
0->A:If A:Then "Y":Else "N":IfEnd
```

## IfEnd

`IfEnd`　Control flow marker　fx-9860GII / fx-9860GIII

Close the innermost open If. Both paths continue at the next statement. A standalone IfEnd has no matching If.

```basic
If 1:Then 2->B:IfEnd:B+3◢
```

## For

`For start->V To end [Step delta]:body:Next`　Statement, no return value　fx-9860GII / fx-9860GIII

Initialize numeric variable V and iterate by the given step. The endpoint is inclusive. The default increment is 1. A missing To or matching Next leaves the loop incomplete.

```basic
0->S:For 1->I To 4:S+I->S:Next:S◢
```

## To

`For start->V To end`　Control flow marker　fx-9860GII / fx-9860GIII

Supply the final numeric bound. This is a value, not a count. To must follow the initializer in a For header.

```basic
For 4->I To 6:I◢Next
```

## Step

`For start->V To end Step delta`　Control flow marker　fx-9860GII / fx-9860GIII

Set the amount added to the counter per iteration. Use a negative value for descending order. A zero step cannot advance the counter past its bound.

```basic
For 5->I To 1 Step -2:I◢Next
```

## Next

`Next`　Control flow marker　fx-9860GII / fx-9860GIII

Update the innermost For counter. Repeat the body while the new value remains in range. Next cannot close a While or Do block.

```basic
For 1->I To 2:I²◢Next
```

## While

`While condition:body:WhileEnd`　Statement, no return value　fx-9860GII / fx-9860GIII

Test before entering the body. An initially false condition runs it zero times. The matching WhileEnd determines the boundary.

```basic
3->N:While N>0:N◢N-1->N:WhileEnd
```

## WhileEnd

`WhileEnd`　Control flow marker　fx-9860GII / fx-9860GIII

Return to the corresponding While and evaluate its condition again. Takes no arguments and cannot terminate a Do loop.

```basic
1->A:While A<8:A*2->A:WhileEnd:A◢
```

## Do

`Do:body:LpWhile condition`　Statement, no return value　fx-9860GII / fx-9860GIII

Enter the body before the first test. It runs at least once. The loop requires a trailing LpWhile and condition.

```basic
0->N:Do:N+1->N:LpWhile N<3:N◢
```

## LpWhile

`LpWhile condition`　Control flow marker　fx-9860GII / fx-9860GIII

Repeat the matching Do body on a true condition and exit on false. The condition is mandatory.

```basic
Do:"N"?->N:LpWhile N<0:N◢
```

## Break

`Break`　Statement, no return value　fx-9860GII / fx-9860GIII

Leave the innermost `For`, `Do` or `While` loop and continue after its end marker. Variables retain the values already assigned. Use this only in a loop body. It takes no nesting count.

```basic
For 1->I To 9:I=3=>Break:Next:I◢
```
