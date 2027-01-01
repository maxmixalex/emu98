# Labels, calls and termination

A label is a digit from 0 to 9, a letter from A to Z, r or θ. A letter names a location independently of the value of the corresponding variable.

## Lbl

`Lbl label`　Control flow marker　fx-9860GII / fx-9860GIII

Mark a destination in this program. Use a digit from 0 to 9 or one variable name from A to Z, 𝚛 or θ. Execution falls through the label without reading the variable. A multi-digit number is not a single label.

```basic
Goto 1:"SKIP":Lbl 1:"END"
```

## Goto

`Goto label`　Statement, no return value　fx-9860GII / fx-9860GIII

Continue after the matching `Lbl` in this program. A variable name identifies a label by name, independently of its value. A missing destination produces Go ERROR. Use `Prog` to call another program.

```basic
3->N:Lbl A:N◢Dsz N:Goto A
```

## Isz

`Isz V`　Statement, no return value　fx-9860GII / fx-9860GIII

Increment numeric variable V. A new value of zero skips the following statement. The operand must be writable.

```basic
-1->A:Isz A:"SKIP":A◢
```

## Dsz

`Dsz V`　Statement, no return value　fx-9860GII / fx-9860GIII

Decrement numeric variable V. A new value of zero skips the following statement. A constant cannot serve as the counter.

```basic
1->A:Dsz A:"SKIP":A◢
```

## Menu

`Menu title,text1,label1,text2,label2,...`　Statement, no return value　fx-9860GII / fx-9860GIII

Show a string title and choices. Confirming an item transfers control to its label. Supply two to nine complete text and label pairs. Each target must exist.

```basic
Menu "UNIT","CM",1,"MM",2:Lbl 1:"CM":Stop:Lbl 2:"MM"
```

## Prog

`Prog "name"`　Statement, no return value　fx-9860GII / fx-9860GIII

Run the named program in main memory from its first statement and continue with the next statement on return. The programs share variables and lists. The name must exist and calls can nest at most ten levels. Save `2*A->A` as DOUBLE before running the example, which gives 12.

```basic
6->A:Prog "DOUBLE":A◢
```

## Return

`Return`　Statement, no return value　fx-9860GII / fx-9860GIII

Resume after the call. In the main program, end execution. Return accepts no result expression. The caller can read a shared variable instead.

```basic
4->A:Return:0->A
```

## Stop

`Stop`　Statement, no return value　fx-9860GII / fx-9860GIII

End the entire call chain, including enclosing loops and callers. Takes no arguments. Changes to shared data remain in place.

```basic
"DONE":Stop:"SKIP"
```
