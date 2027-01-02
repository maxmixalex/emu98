# 4. Reading a series of values

A program can continue after displaying a result. Suppose every circumference measured is positive. Use 0 to mark the end of the table and you can start the program without counting the rows first.

## Repetition and exit

```basic
Do
"C"?->C
C=0=>Break
If C>0
Then C÷π◢
Else "CHECK C"
IfEnd
LpWhile 1
```

The statements from `Do` to `LpWhile` form a loop. The 1 on the last line is always true, so each calculation takes you back to the start. On entering 0 the comparison `C=0` succeeds and `Break` transfers control past the end of the loop. The double arrow `=>` makes a statement conditional. The single arrow `->` in the previous chapter performs an assignment.

On a negative entry the `If` selects the branch following `Else`. The program displays `CHECK C` and immediately asks for another value. Add `◢` after the string to wait for acknowledgement.

## Mean diameter

If all you need is a mean, omit the intermediate displays and pauses. Add up the circumferences, then convert just once.

```basic
0->S:0->N
Do
"C"?->C
If C>0
Then S+C->S
N+1->N
IfEnd
LpWhile C≠0
If N>0
Then S÷(N×π)◢
Else "NO DATA"
IfEnd
```

Whenever control reaches `LpWhile`, S holds the sum of the accepted circumferences and N holds their count. The inputs `12`, `-1`, `18` and `0` give these successive values.

| C | S | N | S÷N |
| --- | --- | --- | --- |
| 12 | 12 | 1 | 12 |
| -1 | 12 | 1 | 12 |
| 18 | 30 | 2 | 15 |
| 0 | 30 | 2 | 15 |

The result is about 4.775. If the first input is 0, N is still 0. The final `If` keeps the program from attempting a division by zero.
