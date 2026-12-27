# CASIO BASIC syntax reference

This page covers programs in PRGM. The examples use the spelling accepted by the program editor. The calculator OS executes each instruction. Available modes, functions and devices depend on the model and OS. The examples change the variables they use. Save any data you need before running them.

## Programs, statements and tokens

A **program name** identifies one entry in the PROGRAM group of main memory. Emu98 accepts names occupying 1 to 8 native bytes. A G1M archive can contain several programs. Choose which entry to edit when opening it. Saving preserves the other entries. Save as .bas for UTF-8 text.

**Statement separators** include newlines and colons. Statements on one line run from left to right. The ◢ command displays the preceding result and pauses until you press `EXE`. Commands mark block boundaries. Indentation has no grammatical effect. A newline occupies one native byte.

A **comment** starts with an ASCII apostrophe. Give a comment its own line. An apostrophe inside double quotes belongs to the string. Use only characters available on the calculator.

```basic
' TRIANGULAR NUMBER
0→S:5→N
For 1→I To N
S+I→S
Next
S◢
```

A **token** is a unit of calculator program storage. One command can take one or two bytes and display several characters. For example, `If ` and `List ` each form a single token including the trailing space. Preserve capitalization and spacing. In `List 1` the space matters. Use Insert command to select the intended command if several look alike.

In the program editor, Left and Right move across whole tokens. Backspace and Delete remove whole tokens. Use **Ω…** to look up a character or native hexadecimal code. When Emu98 recognizes the font in the current ROM, the editor uses its glyphs.

## Text notation and native encoding

**Keyboard operators** in expressions include `->` for →, `=>` for ⇒, `<=` for ≤, `>=` for ≥ and either `!=` or `<>` for ≠. An asterisk, slash and caret can stand for multiplication, division and exponentiation. Ordinary characters typed inside double quotes stay literal.

**Subtraction and negation** have separate codes. In expressions, the editor chooses between them for an ASCII hyphen by examining the preceding token. Where context would change the original code, the source uses − for subtraction (99) and ﹣ for negation (87). An ordinary hyphen in a string is 2D. Both minus signs in `Prog "−−ITOS"` must match the codes in the target program name. Character width normalization in external editors can change the meaning of a token.

**Explicit codes** such as `\x{99}` or `\x{F700}` contain exactly two or four hexadecimal digits. A two-byte token starts with 7F, E5, E6, E7, F7 or F9. A lone 00 cannot be an instruction. The editor keeps explicit codes where ordinary spelling would be ambiguous. The legacy list minimum token 7F2D appears as `\Min(`. Typing `Min(` produces the current 7F99 token.

## Numbers, variables and assignment

**Numeric variables** include A through Z and the calculator symbols 𝚛 and θ. Use 𝚛 (CD) from the character picker to distinguish it from an ordinary lowercase r. Programs share variables with other calculation modes. Initialize them before use. Ans holds the latest result and can change during later calculations.

**Assignment** takes the form `expression→target`. The calculator evaluates the left side and stores the result in the scalar, list, matrix, element or string memory on the right. `0→A~D` sets A through D to zero. Use the equals sign for comparisons.

**Arithmetic expressions** support decimals, grouping, signs, powers, squares, factorials and function calls. Write `2×(A+B)` to make multiplication explicit. The minus sign in `-2²` applies to the square, whereas `(-2)²` squares a negative value. Put parentheses around a denominator that combines division with implied multiplication.

**Functions** can take a prefix, a suffix or arguments in parentheses. `Abs A` gives the absolute value, `A²` the square, `Int A` the integer part and `Frac A` the fractional part. `Ran# ` produces a pseudorandom number. Trigonometric functions use the current angle setting. Use Deg first when a calculation expects degrees.

## Operator precedence

**Evaluation order** starts inside the innermost parentheses. In common expressions, parenthesized function arguments and list or matrix subscripts bind first. Postfix operations such as squares, reciprocals and factorials bind before powers and indexed roots. Prefix negation applies after a square. Explicit multiplication and division precede addition and subtraction. Arithmetic precedes comparisons, which in turn precede logic. And binds more tightly than Or and Xor.

**Implicit multiplication** can have different priorities depending on the model and the type of term that follows it. The Imp Multi setting on the fx-9750GIII also affects the result. Write either `6÷(2×A)` or `(6÷2)×A` to specify the intended grouping. A comma inside a nested function separates arguments of that call only.

## Angle, display and calculation modes

**Deg** selects degrees, **Rad** radians and **Gra** gradians. A right angle measures 90, π÷2 and 100 in the respective modes. Inverse trigonometric results also use this setting.

**Fix** selects a decimal place count, **Sci** a significant digit count in scientific notation and **Norm** a normal display format. The display can show fewer digits than the calculation retains. Use **Rnd** to round to the current display precision.

**Dec**, **Hex**, **Bin** and **Oct** designate decimal, hexadecimal, binary and octal in base calculations. The available commands differ from those in ordinary computation. Bitwise and, or and xor have distinct tokens from logical And, Or and Xor.

## Conditions and logic

**Comparisons** use =, ≠, <, >, ≤ or ≥. Zero means false and a nonzero value means true. For logical expressions such as `(A>0) And (B>0)`, `(A=0) Or (B=0)` and `Not (A=0)`, put each comparison in parentheses.

A **conditional jump ⇒** governs only the next statement. A false condition skips ahead to the next separator. In `A<0⇒0→A:B+1→B` the increment of B always runs.

**If** introduces a condition. **Then** starts the true branch, **Else** starts the optional false branch and **IfEnd** closes the block. Each nested If needs its own IfEnd.

```basic
?→A
If A≥0
Then √A→B
Else √(-A)→B
IfEnd
B◢
```

## Loops

**For** takes the form `For start→variable To end Step increment` and ends with **Next**. The default step is 1. Use a negative step for a descending sequence. The loop includes the last value if the counter reaches it exactly. Avoid a zero step and unintended changes to the counter inside the loop.

```basic
0→S
For 10→I To 2 Step -2
S+I→S
Next
S◢
```

**While** tests its condition before each iteration and returns to the test at **WhileEnd**. **Do** runs the body once before testing the condition after **LpWhile**. Both repeat while their condition is true.

```basic
0→A
While A<3
A+1→A
WhileEnd
Do
A-1→A
LpWhile A>0
A◢
```

**Break** leaves the innermost For, While or Do loop and continues after its closing command. Stop ends the entire run.

## Labels, counters and menus

**Lbl** defines a label. **Goto** transfers control to a matching label in the same program. A label can be a single digit or numeric variable symbol. `Goto A` searches for `Lbl A` independently of the value stored in A.

**Isz** adds 1 to a variable. **Dsz** subtracts 1. Either skips the next statement when the resulting value is zero. This example adds three numbers and skips Goto on the last pass.

```basic
3→N:0→S
Lbl 1
S+N→S
Dsz N:Goto 1
S◢
```

**Menu** takes a title followed by 2 to 9 pairs of option text and target label. Choosing an option jumps to its label. Use an explicit jump where execution would otherwise flow into the next branch.

```basic
Menu "SIZE","SMALL",1,"LARGE",2
Lbl 1
5→N
Goto 3
Lbl 2
10→N
Lbl 3
N◢
```

## Subprograms and termination

**Prog** takes a main memory program name in double quotes. `Prog "AREA"` starts at the first statement of AREA. Subprograms can call other programs. The caller and callee share variables. For example, agree to pass a radius in A and return the area in S. A label cannot be a jump target across program boundaries.

**Return** leaves the current subprogram and continues after the caller’s Prog statement. Reaching the end of the subprogram also returns. A Return in the main program ends execution. **Stop** ends the entire run from any level.

The following main program requires a separate program named AREA.

```basic
?→A
Prog "AREA"
S◢
```

Save the following code as AREA.

```basic
π×A²→S
Return
```

## Input, output and the keyboard

**Prompt input** waits for a number or expression with `?→A`. A string can precede the question mark to prompt the user. A string on a line by itself prints on the text screen. `A◢` displays the value and waits for confirmation.

**ClrText** clears the text screen. **Locate** takes a column, row and item to display, in that order. The text screen has 21 columns and 7 rows, starting at column 1, row 1 in the upper left. The item can be text, a variable or an expression. Erase any leftover characters when replacing longer text.

**Getkey** reads a key code and returns 0 when no key is detected. A held key can produce repeated readings. For one action per press, wait for a release before accepting the next key. This example waits for release and then reads the next key.

```basic
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
ClrText
Locate 1,1,"KEY"
Locate 5,1,K
K◢
```

## Lists and matrices

**List** takes a list number from 1 to 26 in the current list file. `{4,8,12}→List 1` replaces a whole list. Indexing starts at 1. `List 1[2]` reads 8 and `7→List 1[2]` changes the second element.

**Dim** reads or sets dimensions. `Dim List 1` gives the length. `10→Dim List 1` sets it to 10. **Seq(** builds a list by evaluating an expression for successive values. **Sum** adds the elements and **Prod** multiplies them. **SortA(** and **SortD(** sort in place in ascending or descending order.

```basic
Seq(I²,I,1,5,1)→List 1
Sum List 1→S
S◢
```

**Mat** takes a matrix name. `[[1,2][3,4]]→Mat A` supplies the rows, and `Mat A[2,1]` reads row 2, column 1. `{2,3}→Dim Mat B` creates a matrix with two rows and three columns. `Fill(0,Mat B)` sets all its elements to zero. Some models lack matrix commands.

**ClrList** and **ClrMat** delete data. `ClrList 1` clears the first list. `ClrMat A` clears matrix A. Omitting the target can clear the entire group.

## Strings

**Str** takes a number from 1 to 20. `"ABC"→Str 1` stores a string. `Str 1+"D"→Str 2` appends D and stores the result elsewhere. **StrJoin(** also joins two strings.

**StrLen(** returns the length. **StrLeft(** and **StrRight(** take a string and character count. `StrMid("ABCDE",2,3)` reads three characters starting at position 2, yielding BCD. **StrSrc(** searches for a substring and returns its first position. **StrCmp(** compares two strings and returns 0 for equality.

**StrUpr(** converts to uppercase, **StrLwr(** to lowercase and **StrInv(** reverses character order. String memory, lists and matrices occupy separate storage.

## Graphs and pixels

**ViewWindow** takes the minimum, maximum and scale for the horizontal axis followed by the three values for the vertical axis. **PlotOn**, **PlotOff** and **PlotChg** take mathematical x and y coordinates. **F-Line** takes two pairs of endpoint coordinates.

```basic
ViewWindow -6,6,1,-3,3,1
ClrGraph
F-Line -4,-2,4,2
PlotOn 0,2
```

**PxlOn**, **PxlOff**, **PxlChg** and **PxlTest(** use screen pixels in row, column order. **Text** also takes a row and column, then text or an expression. Locate uses the opposite coordinate order. **DrawGraph** and **DrawStat** use previously configured graph settings or statistical data.

## Peripheral communication

**Send(** and **Receive(** use the corresponding device protocols. On models with 38k commands, **OpenComport38k** opens the port, **Send38k** sends the value of an expression and **Receive38k** receives into a variable or list. Use **CloseComport38k** to finish. Both ends must agree on protocol, data type and operation order.

## Debugging and errors

**F5** sends the current program to the emulator and starts it via PRGM. Click the gutter or press **F9** to toggle a breakpoint. With no breakpoints, execution pauses at the first executable statement. **F10** steps over, **F11** steps into, **Shift+F11** steps out and **Shift+F5** stops debugging. Split a line into separate lines to distinguish statements sharing the same line number.

**Syntax ERROR** calls for checking command spelling, separators, quotes, parentheses and block endings. For **Go ERROR**, verify the target label or program name and its exact encoding. For **Dim ERROR**, check sizes, index origins and matrix dimensions. For **Ma ERROR**, inspect divisors, function domains and numeric ranges.

The programming commands here follow chapter 8 of the fx-9860GIII series software manual. See your model’s software manual for specialized functions, command limits and keyboard diagrams.
