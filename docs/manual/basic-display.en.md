# Tables, recursions and graphs

The drawing commands below use formulas and settings already registered on the calculator. Prepare the specified data in the corresponding mode before running each example. Graphs replace the display and generated tables require working memory.

## DrawGraph

`DrawGraph`　Statement, no return value　fx-9860GII / fx-9860GIII

Graph the active GRAPH formulas. Takes no arguments. Select a valid Y1 such as X². An invalid formula prevents evaluation.

```basic
DrawGraph
```

## DrawDyna

`DrawDyna`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw a dynamic graph. No arguments. In DYNA select a formula such as AX, choose A as the dynamic variable and set its endpoints and nonzero step.

```basic
DrawDyna
```

## DrawStat

`DrawStat`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw the selected statistical graph. No arguments. In STAT select a scatter plot with List 1 for x and List 2 for y. Their lengths must match.

```basic
{1,2,3}->List 1:{2,4,3}->List 2:DrawStat
```

## DispF-Tbl

`DispF-Tbl`　Statement, no return value　fx-9860GII / fx-9860GIII

Generate and display the current function table. Select a valid formula such as Y1=X² in TABLE. The step must be nonzero.

```basic
VarRange:1->F Start:5->F End:1->F pitch:DispF-Tbl
```

## DispR-Tbl

`DispR-Tbl`　Statement, no return value　fx-9860GII / fx-9860GIII

Generate and display a recursion table. Register a recurrence and the required initial terms in RECUR. This example requests indices 1 through 5. Missing initial terms prevent evaluation.

```basic
1->R Start:5->R End:DispR-Tbl
```

## DrawWeb

`DrawWeb recurrence[,lines]`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw a cobweb plot. Set a first-order recurrence and initial value in RECUR and specify its recurrence term. The line count defaults to 30. An undefined term cannot be used.

```basic
DrawWeb \x{7FA1},5
```

## PlotPhase

`PlotPhase xseq,yseq`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw a phase plot using two sequences for the horizontal and vertical axes. Generate both columns first. A missing sequence in the table causes a Memory ERROR.

```basic
PlotPhase aₙ,bₙ
```

## VarRange

`VarRange`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Use a table range as the independent variable source. No arguments. Set valid endpoints and a nonzero step before generating a table.

```basic
VarRange:1->F Start:4->F End:1->F pitch
```

## VarList

`VarList n`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Select a list as the function table's independent variable source. The list number is 1 through 26 and the selected list needs data.

```basic
{1,2,4}->List 1:VarList 1
```

## DrawFTG-Con

`DrawFTG-Con`　Statement, no return value　fx-9860GII / fx-9860GIII

Connect adjacent samples of the function values. Takes no arguments. In TABLE select Y1=X² with a range from 1 to 5 and a step of 1. A valid table is required.

```basic
DrawFTG-Con
```

## DrawFTG-Plt

`DrawFTG-Plt`　Statement, no return value　fx-9860GII / fx-9860GIII

Plot individual samples of the function values. Takes no arguments. In TABLE select Y1=X² with a range from 1 to 5 and a step of 1. A valid table is required.

```basic
DrawFTG-Plt
```

## DrawR-Con

`DrawR-Con`　Statement, no return value　fx-9860GII / fx-9860GIII

Connect adjacent samples of the recursion terms. Takes no arguments. In RECUR define a sequence starting at 1 and increasing by 2. A valid table is required.

```basic
DrawR-Con
```

## DrawR-Plt

`DrawR-Plt`　Statement, no return value　fx-9860GII / fx-9860GIII

Plot individual samples of the recursion terms. Takes no arguments. In RECUR define a sequence starting at 1 and increasing by 2. A valid table is required.

```basic
DrawR-Plt
```

## DrawRΣ-Con

`DrawRΣ-Con`　Statement, no return value　fx-9860GII / fx-9860GIII

Connect adjacent samples of the partial sums of recursion terms. Takes no arguments. In RECUR define a sequence starting at 1 and increasing by 2 and generate the column of partial sums. A valid table is required.

```basic
DrawRΣ-Con
```

## DrawRΣ-Plt

`DrawRΣ-Plt`　Statement, no return value　fx-9860GII / fx-9860GIII

Plot individual samples of the partial sums of recursion terms. Takes no arguments. In RECUR define a sequence starting at 1 and increasing by 2 and generate the column of partial sums. A valid table is required.

```basic
DrawRΣ-Plt
```
