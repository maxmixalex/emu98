# 3. Choosing which statements to run

The time to check a reading is before computing the diameter. The expression `C>0` asks a question with a numerical answer, 1 for true and 0 for false. Run this short program with 10, 0 and -1 in turn to see both possible answers.

```basic
"C MM"?->C
C>0◢
```

## Choosing between two branches

Use `If` to act on the comparison. Positive values take the `Then` branch. All other readings take the `Else` branch. The paths meet again at `IfEnd`.

```basic
"C MM"?->C
If C>0
Then C÷(10×π)->D
π×(D÷2)²->A
"AREA CM2"
A◢
Else "CHECK C"◢
IfEnd
```

Use `20×π`, then run the program again with zero. On the second run A still holds the area from the first. Moving `A◢` below `IfEnd` would print that old result for the rejected reading. Keeping the display inside the branch ties it to the assignment on which it depends.

## Taking one extra step

Suppose the tape measures up to 200 mm. Give a warning for a larger reading, but always show the reading for inspection. When just one statement is conditional a shorter form is available.

```basic
"C MM"?->C
C>200=>"OVER RANGE"◢
C◢
```

The message to the right of `=>` appears only if the comparison succeeds. For 200 the reading appears at once. For 201 press [[key:EXE]] after the warning to see it. Changing the comparison to greater than or equal to moves the boundary case, 200, to the other path.
