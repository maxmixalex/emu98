# 10. Choosing a view of the measurements

A report gives exact values. A line graph shows how the readings change over time. A menu can offer both views in a single program. Each selection returns to the menu until the user chooses to quit.

## Routing menu choices

Keep `SUMMARY` from the previous chapter. Save this first version as `MEASURE`. The examples replace `List 1` in the active file and change the graph window.

```basic
{18,23,21,17,21}->List 1
Prog "SUMMARY"
N=0=>Stop
Lbl 0
Menu "READINGS","MEAN",1,"RANGE",2,"QUIT",3
Lbl 1
M◢
Goto 0
Lbl 2
R◢
Goto 0
Lbl 3
Stop
```

Each caption is followed by a label. Selecting RANGE continues at `Lbl 2` and displays the range. Press [[key:EXE]] to execute `Goto 0` and display the menu again. Omitting the first `Goto 0` would cause the range to appear after the mean.

## Adding a graph

Here is the complete `MEASURE` program. The third option now selects GRAPH and label 4 exits the program. Leave one unit on each side of the data and one unit above and below. The vertical range will still be valid if all readings are equal.

```basic
{18,23,21,17,21}->List 1
Prog "SUMMARY"
N=0=>Stop
Lbl 0
Menu "READINGS","MEAN",1,"RANGE",2,"GRAPH",3,"QUIT",4
Lbl 1
M◢
Goto 0
Lbl 2
R◢
Goto 0
Lbl 3
Min(List 1)-1->A
Max(List 1)+1->B
ClrGraph
ViewWindow 0,N+1,1,A,B,1
If N>1
Then For 2->I To N
F-Line I-1,List 1[I-1],I,List 1[I]
Next
IfEnd
Horizontal M◢
Goto 0
Lbl 4
Stop
```

Run the program and select MEAN to see 20. Then select GRAPH. The line should peak at reading 2 and reach its minimum at reading 4. The horizontal reference is at 20. Replace the first line with `{14,15,16}->List 1`. The three readings now lie on a rising straight line. The reference passes through the second reading.

Returning to `Lbl 0` leaves the data in place. To use your own measurements, enter them in the first column of the current STAT file and remove the first line of the program.
