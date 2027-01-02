# 6. Storing and plotting a series

To find the reading farthest from the mean, you need to inspect the readings again after computing their mean. Store them in a list and the program can retrieve each one by number.

## Access by index

```basic
{18,23,21,17,21}->List 1
Dim List 1->N
Sum List 1÷N->M
1->K
For 2->I To N
If Abs (List 1[I]-M)>Abs (List 1[K]-M)
Then I->K
IfEnd
Next
K◢
List 1[K]◢
```

The list is nonempty, so take item 1 as the initial candidate. Starting at item 2, record the current index in K only when the absolute difference from the mean increases. The mean is 20. Items 2 and 4 both differ by 3. The strict inequality retains the earlier one, item 2. Using `≥` instead would retain item 4.

If the data are already in STAT, omit the first line. Check the active list file and make sure the first list contains data.

## Drawing a line graph

Run the following example separately. Use the observation number as the horizontal coordinate and the reading as the vertical coordinate. Each segment needs two adjacent points, so the loop begins at 2.

```basic
{18,23,21,17,21}->List 1
ClrGraph
ViewWindow 0,6,1,15,25,1
For 2->I To Dim List 1
F-Line I-1,List 1[I-1],I,List 1[I]
Next
F-Line 1,20,5,20
```

The last statement draws a horizontal line through the mean. For another sample, adjust the viewing window and substitute the new mean for 20. To specify positions directly by screen row and column, see [Graphics](basic-12-graphics.en.md).

## Choosing units for the two axes

The horizontal axis counts observations and the vertical axis measures length. The viewing window maps the point `(2,23)` to a screen position. The first three arguments of `ViewWindow` give the lower bound, upper bound and scale interval of the horizontal axis. The last three do the same for the vertical axis. Changing a scale interval changes the ticks, without extending the visible range.

Change the upper bound from 25 to 22. The line now meets the edge of the display, but `List 1[2]` is still 23. Restore the window and draw again without entering the readings a second time.
