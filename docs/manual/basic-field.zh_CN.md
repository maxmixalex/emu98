# fx-FD10 Pro 的输入与 CSV 文件

本页采用 fx-FD10 Pro 使用说明书第 6 章的机上记法。通过计算器的 PRGM 菜单插入 CSV 命令。Emu98 的文本编辑器尚无这些专用命令的编码，直接键入同名的字母不会生成相应指令。

示例以存储闪存根目录的 `OBS.CSV` 为输入。将 CSV Separator 设为逗号、CSV Decimal Symbol 设为小数点，保存以下两行纯文本。用双引号围住的字段按文字读取，内部的分隔符也属于字段本身。

```text
"A",12.5
"B",17.5
```

完整的读取程序如下。每轮只执行一次 LoadNextCell。读到字符串时保留它作为标签；读到数值时显示最近的标签和读数。文件末尾的状态只读取一次。例中将先后显示 A 和 12.5、B 和 17.5。程序会写入 List 1、Str 1 和 S。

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

显示 A 到 Z 中指定变量的现值，同时请求输入新的值或表达式。输入不能含多条语句。下例让操作者看到原来的 12.5，再输入修正值。普通 `?->A` 不提供这个附加显示。

```text
12.5->A
"HEIGHT"?A
A◢
```

## CSVInfo

`CSVInfo "path"`

返回包含行数和列数的列表，本例为 {2,2}。行长不同时，列数以最长的一行计。对已用 OpenCSV 打开的同一文件不能执行这条查询。

```text
CSVInfo "SMEM:\\OBS.CSV"->List 1
```

## OpenCSV

`OpenCSV "path"`

打开一个文本数据文件，不返回单元格。路径包括 SMEM 或 SD、目录以及含扩展名的文件名。一次只能打开一个文件。若需从头开始，先关闭再打开。

```text
OpenCSV "SMEM:\\OBS.CSV"
```

## LoadNextCell

`LoadNextCell`

首次定位到第一行第一列，此后逐格前进。返回 {状态,行号,列号}，其中 0 表示空，1 表示数，2 表示文字，-1 表示结束。结束后再次推进会报 Range ERROR。

```text
LoadNextCell->List 1
```

## GetCellValue

`GetCellValue`

读取当前单元格的数值，不移动位置。须先定位；对文字字段求数值将产生 Data ERROR。对示例文件的第一行第二列调用得到 12.5。

```text
GetCellValue->A
```

## GetCellString

`GetCellString`

按文字读取当前单元格，不前进。数值字段也可按文字读入。赋给 Str 时替换原串。

```text
GetCellString->Str 1
```

## CloseCSV

`CloseCSV`

关闭当前文件，没有参数和返回值。程序结束会自动关闭文件。程序需要换文件时应先显式关闭当前文件。

```text
CloseCSV
```
