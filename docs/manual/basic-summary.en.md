# 4. Sharing a calculation between programs

The previous graph uses 20 for the reference line. Replacing the data leaves that line in place because its height is a constant. Put the calculations in a separate program so a report and a graph can both use the same results.

## Agreeing on inputs and results

Create a program named `SUMMARY`. It reads `List 1` in the current file and assigns the count to N, the mean to M and the range to R. It neither prompts for input nor displays results.

```basic
Dim List 1->N
If N=0
Then Return
IfEnd
Sum List 1÷N->M
Max(List 1)-Min(List 1)->R
```

For an empty list the program returns immediately after setting N. The values in M and R might still describe a previous measurement. The caller must check N before using either value. Moving the test past the calculation of the mean would allow division by zero.

## Calling the program

Save the following as `REPORT` alongside `SUMMARY` in main memory. It replaces `List 1` in the current file. Back up any readings you need to keep before running it.

```basic
{18,23,21,17,21}->List 1
Prog "SUMMARY"
If N=0
Then "NO DATA"
Else M◢
R◢
IfEnd
```

Run `REPORT`. At `Prog` the calculator starts `SUMMARY`. Reaching the end of that program returns control to `If N=0`. The display shows 20. Press [[key:EXE]] to see 6, the difference between the largest reading of 23 and the smallest of 17.

Replace the list with `{18,18,18}` and run it again. The mean is now 18 and the range is zero. A zero range means all readings agree. An empty list has no range at all. Keeping the count in N lets the caller distinguish these cases.
