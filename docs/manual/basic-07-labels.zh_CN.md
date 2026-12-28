# 7. 标签与控制转移

```text
jump     ::= "Goto" label
mark     ::= "Lbl" label
menu     ::= "Menu" title ("," item "," label)+
counter  ::= ("Isz" | "Dsz") variable
```

## Lbl 与 Goto

`Lbl A` 定义跳转目标。`Goto A` 在本程序中查找这个标记，A 的数值不影响查找。标签可用单个数字或数值变量符号。禁止跳到另一程序内的标签。

## Isz 与 Dsz

`Isz N` 先将 N 加一，`Dsz N` 先将 N 减一。两条命令都在新值为 0 时跳过下一条语句。

```basic
3→N:0→S
Lbl 1
S+N→S
Dsz N:Goto 1
S◢
```

S 依次累加 3、2、1。N 变为 0 时跳过 Goto，显示 6。

## Menu

`Menu "title","item",label,…` 的标题后接 2 至 9 组“选项文字、目标标签”。选择后直接跳转。每个分支的结束位置要明确，避免顺序进入下一个选项。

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

选 SMALL 时，Goto 3 跳过赋值 10 的语句。

[目录](basic.zh_CN.md)　[‹ 循环语句](basic-06-loops.zh_CN.md)　[子程序与终止 ›](basic-08-calls.zh_CN.md)
