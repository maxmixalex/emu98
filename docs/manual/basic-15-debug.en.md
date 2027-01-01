# Debugging at source level

## Reaching a breakpoint

This program sums the first five odd numbers. Place the cursor on line four and press F9 or click beside the line number, then press F5. The editor sends the program to the calculator and starts it in PRGM. At a breakpoint the highlighted statement is about to run. Starting without breakpoints stops at the first executable statement.

```basic
0->S
For 1->I To 5
2×I-1->A
S+A->S
Next
S◢
```

At the first stop A is 1 and S is 0. Press F10 to execute the statement and S becomes 1. Press F5 to continue. At the next stop A is 3. To inspect several statements separated by colons on a single line, put them on separate lines first.

## Conditions and hit counts

Right-click the breakpoint or press Shift+F9 to edit it. Set the condition to `A≥5 And S<9`. On the third visit to line four A is 5 and S is 4, satisfying the condition. On the fourth visit S is already 9 and execution continues. To stop on a particular visit regardless of the values, select a hit count and enter `3`.

The debugger evaluates conditions. Scalars, constants, arithmetic, comparisons and logical operations are available. Assignment, function calls and subscripts are excluded. To inspect a list item, assign it to a variable in the program and test the variable on the following line.

## Stepping into and out of a program

At a `Prog` statement, press F11 to enter the called program and Shift+F11 to run until it returns. If only the result is of interest, use F10 to step over the call. Shift+F5 stops debugging. For errors reported by the calculator see [Error messages](basic-errors.en.md).
