# Spreadsheet formulas

A spreadsheet lets you see how changing one observation affects a calculation before you turn it into a program. Enter 2, 3, 4 and 11 in B1 through B4. Enter `=CellMean(B1:B4)` in C1. The result is 5. Change B4 to 7 and recalculate. The value shown in C1 changes to 4, and the formula is still there.

The seven functions below belong to spreadsheet formulas in S-SHT. They are unavailable as PRGM instructions. Each reads the current sheet and returns one value, leaving the cells it reads unchanged. To work with these readings in a program, store the column in a list and use the operations in [Lists and matrices](basic-10-arrays.en.md). List numbers refer to the current list file. They have no fixed correspondence to spreadsheet columns.

The functions are described in chapter 9 of the fx-9860G series 1.11, fx-9860GII 2.11 and fx-9860GIII 3.50 software guides and chapter 7 of the fx-FD10 Pro guide. The fx-9750GIII also includes the spreadsheet. The fx-9750GII, fx-7400GII and fx-7400GIII lack this mode.

## References and recalculation

A formula starts with `=`. Columns run from A to Z and rows from 1 to 999. The colon in `B1:C4` selects a rectangular range of eight cells, including both corners. When you copy a formula down one row, `B1` becomes `B2`. The `$` prefix fixes one coordinate. For example, `B$1` stays on row 1, and `$B$1` always refers to the same cell.

Use RECAL on the file menu to recalculate the current sheet. With Auto Calc off, changes to source data can leave stale results. Recalculate before checking the results or exporting data. A direct or indirect reference to the formula's own cell causes `Circular ERROR`. For example, putting `=CellSum(B1:B4)` in B4 includes the total in its own sum. Move the formula out of the range or end the range at B3.

Each example below uses the original column of 2, 3, 4 and 11. Enter formulas in empty cells outside column B.

## CellIf

`CellIf(condition, true_expression, false_expression)`

An equality or inequality selects one of the two results. To count only the portion of a reading above 10, enter `=CellIf(B4>10,B4-10,0)`. It returns 1. At exactly 10 it returns 0. Each branch supplies a value. Use the program statement If when a branch needs to execute a sequence of statements.

## CellMin

`CellMin(first:last)`

Returns the smallest number in the range. `=CellMin(B1:B4)` returns 2. If several readings share the minimum, you still get one value, with no information about which rows contain it.

## CellMax

`CellMax(first:last)`

Returns the largest number. To calculate the spread without sorting the data, use `=CellMax(B1:B4)-CellMin(B1:B4)`. The result is 9.

## CellMean

`CellMean(first:last)`

Returns the arithmetic mean. `=CellMean(B1:B4)` divides the total of 20 by the count of 4 and returns 5. Each observation has equal weight. Including a column of frequencies in the range would treat those counts as additional readings.

## CellMedian

`CellMedian(first:last)`

Returns the middle observation in order of magnitude, or the average of the middle pair for an even number of observations. The sheet retains its original order. `=CellMedian(B1:B3)` returns 3 and `=CellMedian(B1:B4)` returns 3.5. Increasing the largest observation raises the mean and leaves the median unchanged in this example.

## CellSum

`CellSum(first:last)`

Returns the sum. `=CellSum(B1:B4)` returns 20. For a running total, put `=CellSum(B$1:B1)` in C1 and copy it down to C4. The start stays fixed while the end moves down one row at a time. The results are 2, 5, 9 and 20.

## CellProd

`CellProd(first:last)`

Returns the product. `=CellProd(B1:B4)` returns 264. Changing B2 to zero makes the product zero. Multiplication can quickly exceed the calculator's numeric range. If a `Ma ERROR` occurs, check the units and orders of magnitude of the factors.
