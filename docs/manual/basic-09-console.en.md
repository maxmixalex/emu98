# Input, output and separators

The text and graphics displays have separate contents. The text display has seven rows of 21 character cells. For key input examples, release the [[key:EXE]] key used to start the program.

## `?`

`[prompt]?->target`　Statement, no return value　fx-9860GII / fx-9860GIII

Display an optional prompt of up to 255 bytes and wait for input. Press [[key:EXE]] to evaluate the expression and replace the previous contents of the target. A constant cannot receive the result.

```basic
"SIDE"?->A:A²◢
```

## ◢

`expression◢`　Display separator　fx-9860GII / fx-9860GIII

Display the result and pause until [[key:EXE]]. This also ends the statement, so no additional colon is needed. Provide a displayable result.

```basic
2+3◢4+5◢
```

## `:`

`statement:statement`　Statement separator　fx-9860GII / fx-9860GIII

Separate statements on a line without waiting for input. Inside quotes it is ordinary text. It cannot replace a comma between arguments.

```basic
1->A:2->B:A+B◢
```

## `'`

`'comment`　Comment delimiter　fx-9860GII / fx-9860GIII

An apostrophe begins a comment up to the next colon, carriage return or display separator. The statement after a colon still runs. Here AC is ignored and the program stores and displays 2.

```basic
'AC:2->A:A◢
```

## `->`

`expression->target`　Assignment operator　fx-9860GII / fx-9860GIII

Evaluate the left side and write the result into the variable, list, matrix or element on the right. Type and dimensions must be compatible.

```basic
3+4->A:A◢
```

## `=>`

`condition=>statement`　Conditional jump operator　fx-9860GII / fx-9860GIII

Execute the next statement for a nonzero test result. Otherwise skip to the next statement boundary. Compared operands must support the relation used.

```basic
5->A:A>0=>"POSITIVE"
```

## ClrText

`ClrText`　Statement, no return value　fx-9860GII / fx-9860GIII

Clear the text screen. No rectangle arguments are accepted. To preserve surrounding text, write spaces with Locate instead.

```basic
ClrText:Locate 1,1,"READY"
```

## Locate

`Locate column,row,item`　Statement, no return value　fx-9860GII / fx-9860GIII

Write a value or string without pausing. Valid columns are 1 through 21 and rows 1 through 7. Shorter replacements leave any remaining cells unchanged.

```basic
ClrText:Locate 3,2,"N=":Locate 5,2,42
```

## Getkey

`Getkey`　Function　fx-9860GII / fx-9860GIII

Return the latest key code or zero if none was detected. No arguments are accepted. A held key may produce repeated readings. This example waits for a release before a new press.

```basic
While Getkey!=0:WhileEnd:Do:Getkey->K:LpWhile K=0:K◢
```

## `=`

`a=b`　Comparison operator　fx-9860GII / fx-9860GIII

Return 1 when the two real operands are equal and 0 otherwise. Both sides require numeric expressions.

```basic
4=4◢
```

## `!=`

`a!=b`　Comparison operator　fx-9860GII / fx-9860GIII

Return 1 when the two real operands are different and 0 otherwise. Both sides require numeric expressions.

```basic
4!=5◢
```

## `>`

`a>b`　Comparison operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand exceeds the right and 0 otherwise. Both sides require numeric expressions.

```basic
5>4◢
```

## `<`

`a<b`　Comparison operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand is smaller and 0 otherwise. Both sides require numeric expressions.

```basic
4<5◢
```

## `>=`

`a>=b`　Comparison operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand is at least the right and 0 otherwise. Both sides require numeric expressions.

```basic
5>=5◢
```

## `<=`

`a<=b`　Comparison operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand is at most the right and 0 otherwise. Both sides require numeric expressions.

```basic
4<=4◢
```

## Line break

`Enter`　Statement separator　fx-9860GII / fx-9860GIII

End the current statement and begin a new one on the next line. A line break alone neither shows a result nor waits for a key. A trailing operator must have its operand on the same line. Word wrap in the editor leaves the stored program unchanged.

```basic
2->A
A+3◢
```
