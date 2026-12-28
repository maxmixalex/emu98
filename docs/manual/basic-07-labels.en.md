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

[Table of contents](basic.en.md)　[‹ Iteration](basic-06-loops.en.md)　[Subprograms and termination ›](basic-08-calls.en.md)
