# 5. Counting repetitions

The last program used zero to mark the end of the input. A numbered sheet of five readings needs no end marker. A variable I can count from 1 to 5 and request a reading at each step.

## Accumulating a total

```basic
0->S
For 1->I To 5
"C"?->C
S+C->S
Next
S÷5◢
```

`For` sets I to 1 before the first reading. `Next` adds one to I and returns to the prompt while the count is at most 5. Enter 18, 23, 21, 17 and 21. The successive totals are 18, 41, 62, 79 and 100. The displayed mean circumference is 20. Dividing it by π gives the mean diameter.

Notice the position of the first line. Moving it below `For` would erase the previous total on every pass and divide the last reading, 21, by five. The value that must survive the next pass determines where its initialization belongs.

## Waiting inside a loop

A bad reading should be replaced without consuming a position on the sheet. Use one loop to advance through the sheet and another to request a positive value for the current position.

```basic
0->S
For 1->I To 5
Do
"C"?->C
LpWhile C≤0
S+C->S
Next
S÷5◢
```

Insert an extra zero after 23, then enter 21, 17 and 21 as before. The mean should still be 20. S and C can no longer tell us the second reading, however. To answer that question we must keep the individual observations.
