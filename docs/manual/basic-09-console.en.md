# Input, output and separators

The text and graphics displays have separate contents. The text display has seven rows of 21 character cells. For key input examples, release the [[key:EXE]] key used to start the program.

## `?`

`[prompt]?->target`　Command, no return value　fx-9860GII / fx-9860GIII

Show the optional prompt string and wait for input. Press [[key:EXE]] to evaluate and store the result. Supply a valid expression and a writable target.

```basic
"SIDE"?->A:A²◢
```

## ◢

`expression◢`　Command, no return value　fx-9860GII / fx-9860GIII

Display the result and pause until [[key:EXE]]. This also ends the statement, so no additional colon is needed. Provide a displayable result.

```basic
2+3◢4+5◢
```

## `:`

`statement:statement`　Command, no return value　fx-9860GII / fx-9860GIII

Separate statements on a line without waiting for input. Inside quotes it is ordinary text. It cannot replace a comma between arguments.

```basic
1->A:2->B:A+B◢
```

## `'`

`'comment`　Command, no return value　fx-9860GII / fx-9860GIII

Ignore the rest of this line and resume on the next line. A colon in the comment does not resume execution. Comment text is limited to 255 bytes.

```basic
'AREA
```

## `->`

`expression->target`　Assignment　fx-9860GII / fx-9860GIII

Evaluate the left side and write the result into the variable, list, matrix or element on the right. Type and dimensions must be compatible.

```basic
3+4->A:A◢
```

## `=>`

`condition=>statement`　Command, no return value　fx-9860GII / fx-9860GIII

Execute the next statement for a nonzero test result. Otherwise skip to the next statement boundary. Compared operands must support the relation used.

```basic
5->A:A>0=>"POSITIVE"
```

## ClrText

`ClrText`　Command, no return value　fx-9860GII / fx-9860GIII

Clear the text screen. No rectangle arguments are accepted. To preserve surrounding text, write spaces with Locate instead.

```basic
ClrText:Locate 1,1,"READY"
```

## Locate

`Locate column,row,item`　Command, no return value　fx-9860GII / fx-9860GIII

Write a value or string without pausing. Valid columns are 1 through 21 and rows 1 through 7. Shorter replacements leave any remaining cells unchanged.

```basic
ClrText:Locate 3,2,"N=":Locate 5,2,42
```

## Getkey

`Getkey`　Function or operator　fx-9860GII / fx-9860GIII

Return the latest key code or zero if none was detected. No arguments are accepted. A held key may produce repeated readings. This example waits for a release before a new press.

```basic
While Getkey!=0:WhileEnd:Do:Getkey->K:LpWhile K=0:K◢
```

## `=`

`a=b`　Function or operator　fx-9860GII / fx-9860GIII

Return 1 when the two real operands are equal and 0 otherwise. Both sides require numeric expressions.

```basic
4=4◢
```

## `!=`

`a!=b`　Function or operator　fx-9860GII / fx-9860GIII

Return 1 when the two real operands are different and 0 otherwise. Both sides require numeric expressions.

```basic
4!=5◢
```

## `>`

`a>b`　Function or operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand exceeds the right and 0 otherwise. Both sides require numeric expressions.

```basic
5>4◢
```

## `<`

`a<b`　Function or operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand is smaller and 0 otherwise. Both sides require numeric expressions.

```basic
4<5◢
```

## `>=`

`a>=b`　Function or operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand is at least the right and 0 otherwise. Both sides require numeric expressions.

```basic
5>=5◢
```

## `<=`

`a<=b`　Function or operator　fx-9860GII / fx-9860GIII

Return 1 when the left operand is at most the right and 0 otherwise. Both sides require numeric expressions.

```basic
4<=4◢
```
