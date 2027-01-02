# Input and CSV files on the fx-FD10 Pro

The notation here follows chapter 6 of the fx-FD10 Pro User’s Guide. Insert CSV commands from PRGM on the device. The Emu98 source editor has no token mappings for these model-specific commands. Typing their letters separately cannot create the instructions.

Use `OBS.CSV` in the root of storage memory. Set CSV Separator to comma and CSV Decimal Symbol to period. Save the following two lines as plain text. Quoted fields are text, including any delimiter between the quotes.

```text
"A",12.5
"B",17.5
```

The complete program advances exactly once per pass. A text field becomes the label for the next reading. A numeric field displays the current label and value. The end-of-file state is consumed once. Expect A and 12.5, then B and 17.5. This example uses List 1, Str 1 and S.

```text
OpenCSV "SMEM:\\OBS.CSV"
Do
LoadNextCell->List 1
List 1[1]->S
If S=2
Then GetCellString->Str 1
IfEnd
If S=1
Then Str 1◢
GetCellValue◢
IfEnd
LpWhile S≠-1
CloseCSV
```

## ?A

`[prompt]?variable`

Display the old value of a variable A through Z while prompting for its replacement. Supply one value or expression, never multiple statements. Here the operator sees 12.5 before entering a correction. Ordinary `?->A` lacks the extra display.

```text
12.5->A
"HEIGHT"?A
A◢
```

## CSVInfo

`CSVInfo "path"`

Return a list containing row and column counts, {2,2} here. The longest row determines the column count. The file being inspected must not already be open through OpenCSV.

```text
CSVInfo "SMEM:\\OBS.CSV"->List 1
```

## OpenCSV

`OpenCSV "path"`

Open a delimited file without fetching a cell. Include the volume SMEM or SD, directories and filename with extension. Only one file may be open. Close and reopen to start over.

```text
OpenCSV "SMEM:\\OBS.CSV"
```

## LoadNextCell

`LoadNextCell`

Select the first cell on the first call and advance thereafter. Return {status,row,column}. Status 0 denotes empty, 1 numeric, 2 text and -1 end of file. Advancing again after end raises Range ERROR.

```text
LoadNextCell->List 1
```

## GetCellValue

`GetCellValue`

Read the selected cell as a number without advancing. Select a cell first. A text field causes Data ERROR. Row one column two of the example returns 12.5.

```text
GetCellValue->A
```

## GetCellString

`GetCellString`

Read the current cell as text without advancing. Numeric data can also be read as a string. Assigning to Str replaces the previous text.

```text
GetCellString->Str 1
```

## CloseCSV

`CloseCSV`

Close the active file. There are no arguments or return value. Program termination closes the file automatically. Close it explicitly before opening another one in the same program.

```text
CloseCSV
```
