# 标签、调用和终止

标签标识符可以是数字 0 到 9、字母 A 到 Z、r 或 θ。字母作为名字使用，标签不随同名变量的值变化。

## Lbl

`Lbl label`　命令，无返回值　fx-9860GII / fx-9860GIII

标记本程序中可供跳转的位置。顺序执行经过此处时继续执行下一条。不能用多位数字作为一个标签。

```basic
Goto 1:"SKIP":Lbl 1:"END"
```

## Goto

`Goto label`　命令，无返回值　fx-9860GII / fx-9860GIII

从本程序的同名标签继续。目标必须存在于当前程序中，不能用另一个程序中的标签代替。

```basic
3->N:Lbl A:N◢Dsz N:Goto A
```

## Isz

`Isz V`　命令，无返回值　fx-9860GII / fx-9860GIII

给数值变量 V 加 1。若更新后的值为 0，跳过紧接的一条语句。参数必须能被写入。

```basic
-1->A:Isz A:"SKIP":A◢
```

## Dsz

`Dsz V`　命令，无返回值　fx-9860GII / fx-9860GIII

给数值变量 V 减 1。若更新后的值为 0，跳过紧接的一条语句。不能用常量代替变量。

```basic
1->A:Dsz A:"SKIP":A◢
```

## Menu

`Menu title,text1,label1,text2,label2,...`　命令，无返回值　fx-9860GII / fx-9860GIII

显示字符串标题和选项，确认后转到选定项的标签。需要 2 到 9 组完整的文字和标签，目标标签必须存在。

```basic
Menu "UNIT","CM",1,"MM",2:Lbl 1:"CM":Stop:Lbl 2:"MM"
```

## Prog

`Prog "name"`　命令，无返回值　fx-9860GII / fx-9860GIII

从头执行主存储器中的指定程序，正常返回后执行下一条语句。找不到程序名时出错。先将 `2*A->A` 存为 DOUBLE，再运行例子，结果为 12。

```basic
6->A:Prog "DOUBLE":A◢
```

## Return

`Return`　命令，无返回值　fx-9860GII / fx-9860GIII

从子程序返回调用点之后。在主程序中执行时结束程序。不能在 Return 后附加结果表达式，调用双方通过共享变量传值。

```basic
4->A:Return:0->A
```

## Stop

`Stop`　命令，无返回值　fx-9860GII / fx-9860GIII

立即结束整个调用链，包括当前循环和所有调用者。没有参数。停止前对共享数据的修改仍然保留。

```basic
"DONE":Stop:"SKIP"
```
