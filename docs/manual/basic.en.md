# CASIO BASIC reference

**PRGM** executes tokenized statements on the calculator. The forms below use Emu98 source notation and the command set in chapter 8 of the fx-9860GIII series software manual. Availability varies by model and OS. Examples modify the named variables, data and graph settings.

## Command index

| Category | Statements, functions and operators |
| --- | --- |
| Statements | [→　:　◢　?　⇒](basic-13-statements.en.md)　[Token encoding](basic-02-tokens.en.md) |
| Control | [If](basic-04-tests.en.md#if)　[For](basic-05-loops.en.md#for)　[While](basic-05-loops.en.md#while)　[Do](basic-05-loops.en.md#do)　[Break](basic-05-loops.en.md#break) |
| Transfers | [Lbl　Goto　Isz　Dsz　Menu](basic-06-labels.en.md)　[Prog　Return　Stop](basic-07-calls.en.md) |
| Numbers | [Abs　Int　Intg　Frac](basic-14-numbers.en.md)　[Angles and display](basic-03-values.en.md)　[RanInt#](basic-14-numbers.en.md#ranint) |
| Data | [List](basic-09-arrays.en.md#list)　[Mat](basic-09-arrays.en.md#mat)　[Fill　Augment　Trn](basic-15-transform.en.md)　[Str](basic-10-strings.en.md) |
| Screen and keypad | [Locate　Getkey](basic-08-console.en.md)　[ViewWindow　Text　PxlTest](basic-11-graphics.en.md) |
| Peripherals | [Send　Receive　OpenComport38k](basic-12-debug.en.md) |

**Notation**　Command names follow the calculator. Replace lowercase placeholders such as `expr` and `target`. Line breaks in syntax blocks separate statements. Enter the brackets in list indices and matrix literals exactly as shown.

## Topics

| Topic | Reference |
| --- | --- |
| [Programs and files](basic-01-program.en.md) | PRGM, G1M, comments and separators |
| [Tokens and character codes](basic-02-tokens.en.md) | Commands, minus signs and hexadecimal escapes |
| [Values and operators](basic-03-values.en.md) | Assignment, precedence, angles and precision |
| [Tests and branches](basic-04-tests.en.md) | Logic, ⇒, If, Then, Else and IfEnd |
| [Loops and exits](basic-05-loops.en.md) | For, While, Do, Break and bounds |
| [Labels and menus](basic-06-labels.en.md) | Lbl, Goto, Isz, Dsz and Menu |
| [Subprogram calls](basic-07-calls.en.md) | Prog, Return, Stop and shared variables |
| [Text and keys](basic-08-console.en.md) | ?, ◢, ClrText, Locate and Getkey |
| [Lists and matrices](basic-09-arrays.en.md) | List, Mat, Dim, Seq, reductions and sorting |
| [Strings](basic-10-strings.en.md) | Str, joining, slicing, search and comparison |
| [Drawing and pixels](basic-11-graphics.en.md) | ViewWindow, Plot, Pxl, Text and F-Line |
| [Links and debugging](basic-12-debug.en.md) | Serial commands, stepping, breakpoints and errors |
| [Statement structure](basic-13-statements.en.md) | Separators, skip boundaries, evaluation and output |
| [Numeric functions](basic-14-numbers.en.md) | Domains, rounding, combinations and random numbers |
| [List statistics and matrix operations](basic-15-transform.en.md) | Shape, dimensions and mutations |
