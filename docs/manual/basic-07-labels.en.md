# 7. Labels and transfers of control

```text
jump     ::= "Goto" label
mark     ::= "Lbl" label
menu     ::= "Menu" title ("," item "," label)+
counter  ::= ("Isz" | "Dsz") variable
```

## Lbl and Goto

`Lbl A` marks a target. `Goto A` finds that label in this program regardless of the value of A. Use a single digit or a numeric variable symbol. A jump cannot cross a program boundary.

## Isz and Dsz

`Isz N` increments N and `Dsz N` decrements it. Both skip the following statement when the new value is zero.

```basic
3→N:0→S
Lbl 1
S+N→S
Dsz N:Goto 1
S◢
```

S accumulates 3, 2 and 1. When N reaches zero, execution skips Goto and displays 6.

## Menu

After the title in `Menu "title","item",label,…` supply 2 to 9 pairs of option text and target label. A selection jumps straight to the label. End each branch explicitly to prevent fall-through.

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

For SMALL, Goto 3 skips the assignment of 10.

## Returning to a menu

`Menu` transfers control to the label associated with the selected item. To display the menu again after an operation, branch back at the end of the corresponding code.

```basic
0→A
Lbl M
Menu "COUNT","ADD",1,"SHOW",2,"END",3
Lbl 1
A+1→A
Goto M
Lbl 2
A◢
Goto M
Lbl 3
Stop
```

Initialisation precedes `Lbl M`, so returning to the menu preserves the count. After SHOW, press [[key:EXE]] to resume at `Goto M`. Without that second jump, execution would fall through `Lbl 3` and terminate the program.

> [!NOTE]
> `Goto` saves no return address. Use [Prog](basic-08-calls.en.md) to execute the same code from several places and return to each caller.
