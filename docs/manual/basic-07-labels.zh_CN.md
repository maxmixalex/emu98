# 6. 标签与控制转移

```text
label_stmt ::= "Lbl" label
jump       ::= "Goto" label
counter    ::= ("Isz" | "Dsz") variable
menu       ::= "Menu" title ("," item "," label){2,9}
```

## Lbl 和 Goto

标签是单个数字或数值变量符号，作用域为本程序。`Goto A` 寻找 `Lbl A`，与变量 A 的值无关。找不到时产生 Go ERROR。顺序执行到标签时继续执行其后的语句。

```basic
Lbl A
?->N
N<1=>Goto A
N²◢
```

## Isz 和 Dsz

`Isz` 加一，`Dsz` 减一。两者都在新值恰为零时跳过下一条语句。在下例的最后一轮中，N 由 1 变为 0，跳过 `Goto 1`，显示 24。初始值应取正整数，否则递减时可能永远到不了零。

```basic
4->N:1->P
Lbl 1
P×N->P
Dsz N:Goto 1
P◢
```

## Menu

标题后列出 2 到 9 对选项文字和目标标签。选中某项等同于转到指定标签。标签之间没有隐含的跳转，分支末尾需要直接说明接下来要做什么。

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

若去掉 `Goto 3`，选择第一项后还会显示立方。
