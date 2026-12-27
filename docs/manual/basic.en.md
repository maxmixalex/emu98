# CASIO BASIC reference

**PRGM** executes tokenized statements on the calculator. The forms below use Emu98 source notation and the command set in chapter 8 of the fx-9860GIII series software manual. Availability varies by model and OS. Examples modify the named variables, data and graph settings.

## Common forms

| Task | Example | Result |
| --- | --- | --- |
| Store | `1→A` | A becomes 1 |
| Compare | `A=1` | 1 if equal |
| Prompt | `?→B` | Store input in B |
| Display and pause | `A+B◢` | EXE resumes |
| Run | **F5** | Send and debug |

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
