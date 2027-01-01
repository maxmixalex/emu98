# String functions

String arguments accept quoted text or Str variables. Positions start at 1 and count calculator characters. Functions return new values without changing their operands unless an explicit destination is specified.

## Str

`Str n`　Data access　fx-9860GII / fx-9860GIII

Read string slot n or replace it by assignment. The index is an integer from 1 to 20. The assigned value must be a string.

```basic
"ABC"->Str 1:Str 1◢
```

## StrLen

`StrLen(s)`　Function　fx-9860GII / fx-9860GIII

Return the character count, which can differ from the displayed width. A numeric expression alone is not a string.

```basic
StrLen("AB-CD")◢
```

## StrLeft

`StrLeft(s,n)`　Function　fx-9860GII / fx-9860GIII

Take n characters from the left as a new string, leaving the source intact. Use an integer n from 0 through 9999. Here the result is AB.

```basic
StrLeft("AB123",2)◢
```

## StrRight

`StrRight(s,n)`　Function　fx-9860GII / fx-9860GIII

Take n characters from the right and return them in their original order. Use an integer n from 0 through 9999. Here the result is 123.

```basic
StrRight("AB123",3)◢
```

## StrMid

`StrMid(s,start[,length])`　Function　fx-9860GII / fx-9860GIII

Return a substring of length characters beginning at start. Omitting the length extends the result through the last character. The first character has position 1. The documented range for the integer start is 0 to 9999. Here the result starts at the third character and continues to the end.

```basic
StrMid("AB123",3)◢
```

## StrSrc

`StrSrc(s,part[,start])`　Function　fx-9860GII / fx-9860GIII

Search s for part from position start, defaulting to the beginning. Return the first matching position in the original string or 0 if there is no match. Use an integer start from 0 through 9999. Here the search begins at the second position and finds A at position 4.

```basic
StrSrc("ABCA","A",2)◢
```

## StrCmp

`StrCmp(a,b)`　Function　fx-9860GII / fx-9860GIII

Compare two strings by character code. Return -1, 0 or 1 for a first string that sorts before, matches or sorts after the second. Both operands must be strings.

```basic
StrCmp("A","B")◢
```

## StrJoin

`StrJoin(a,b)`　Function　fx-9860GII / fx-9860GIII

Append string b to string a. Supply two strings. The joined result requires enough space for both parts.

```basic
StrJoin("12"," KM")◢
```

## `+`

`a+b`　Concatenation operator　fx-9860GII / fx-9860GIII

Concatenate two string operands. A number cannot be added directly to a string.

```basic
"AB"+"CD"->Str 1:Str 1◢
```

## StrUpr

`StrUpr(s)`　Function　fx-9860GII / fx-9860GIII

Return a string with uppercase letters. Supply one string. Digits remain unchanged.

```basic
StrUpr("Ab2")◢
```

## StrLwr

`StrLwr(s)`　Function　fx-9860GII / fx-9860GIII

Return a string with lowercase letters. A numeric variable alone is not a valid argument.

```basic
StrLwr("Ab2")◢
```

## StrInv

`StrInv(s)`　Function　fx-9860GII / fx-9860GIII

Reverse the character order in one required string. The example returns CBA.

```basic
StrInv("ABC")◢
```

## StrRotate

`StrRotate(s[,n])`　Function　fx-9860GII / fx-9860GIII

Rotate a string by integer n from -9999 through 9999. Positive values rotate left and negative values rotate right. Omit n to rotate left once. Characters that leave one end reappear at the other. Here the result is BCDA.

```basic
StrRotate("ABCD",1)◢
```

## StrShift

`StrShift(s[,n])`　Function　fx-9860GII / fx-9860GIII

Shift a string by integer n from -9999 through 9999, discarding characters that leave the string. Return the remaining substring. Positive shifts go left, negative shifts go right. Omit n to shift left once.

```basic
StrShift("ABCD",-1)◢
```

## Exp

`Exp(s)`　Function　fx-9860GII / fx-9860GIII

Evaluate an expression stored in a string using current variable values. Return the result. Invalid syntax or a calculation error such as division by zero stops evaluation.

```basic
Exp("12")◢
```

## Exp>Str

`Exp>Str(formula,dest)`　Statement, no return value　fx-9860GII / fx-9860GIII

Convert a defined graph or recursion formula to text and replace the destination Str variable. The destination must be a string variable. Define Y1 in GRAPH first and use the native formula token. `\x{F937}` includes the opening parenthesis and `\Y ` selects the graph function.

```basic
\x{F937}\Y 1,Str 1):Str 1◢
```
