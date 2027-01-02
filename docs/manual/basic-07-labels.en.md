# 6. Labels and transfers of control

```text
label_stmt ::= "Lbl" label
jump       ::= "Goto" label
counter    ::= ("Isz" | "Dsz") variable
menu       ::= "Menu" title ("," item "," label){2,9}
```

## Lbl and Goto

A label is a single digit or numeric variable symbol local to the program. `Goto A` looks for `Lbl A` regardless of the value of A. Failure to find it produces Go ERROR. Sequential execution passes through a label to the following statement.

```basic
Lbl A
?->N
N<1=>Goto A
N²◢
```

## Isz and Dsz

`Isz` increments and `Dsz` decrements by one. Both skip the following statement if the result is exactly zero. In the last iteration below N goes from 1 to 0, skipping `Goto 1` and displaying 24. Begin with a positive integer or repeated subtraction may never reach zero.

```basic
4->N:1->P
Lbl 1
P×N->P
Dsz N:Goto 1
P◢
```

## Menu

Supply 2 to 9 pairs of item text and destination label after the title. Choosing an item transfers execution to its label. There is no implicit jump between labels. Specify where execution is to go at the end of each branch.

```basic
?->A
Menu "POWER","SQUARE",1,"CUBE",2
Lbl 1
A²◢
Goto 3
Lbl 2
A^3◢
Lbl 3
Stop
```

Omitting `Goto 3` would also display the cube after choosing the first item.

## Transfers and return positions

`Goto` changes only the next execution position. Even when the target label precedes a shared calculation, completion of that calculation cannot return automatically to the instruction following `Goto`. The same is true of a `Menu` destination. Use [Prog](basic-08-calls.en.md) when a calculation needs to return to either of two callers.

A menu can appear before any particular branch destination is needed. A missing label on one path may therefore go unnoticed while another path works. Follow each option from its label to the instruction that ends that path.
