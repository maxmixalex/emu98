# 9. 文本输入与输出

程序可在执行到 `?` 时等待读数，也可以在循环中调用 `Getkey`，随按键改变屏幕上的内容。前者接受完整的表达式，后者每次只返回一个键码。

## 输入与显示

```text
?→target
"prompt"?→target
expression◢
```

`?` 暂停执行并显示问号。给出提示字符串时，问号紧跟在提示文字后面。输入一个值或一个表达式，按 [[key:EXE]] 确认。计算器先求值，再将结果存入目标。输入中不能用 `:` 连接多条语句。

`◢` 显示紧挨在它前面的结果，并等待按 [[key:EXE]] 继续。单独写一行字符串可以输出一行文字。换行和 `:` 本身都不会使程序暂停。

```basic
"LENGTH"?→A
"WIDTH"?→B
"AREA"
A×B◢
"PERIMETER"
2×(A+B)◢
```

依次输入 `3+2` 和 `4`。第一次停下时，`A` 与 `B` 的值是 5 和 4，面积为 20。继续执行，周长为 18。若希望两个结果同时可见，可用 [Locate](basic-09-console.zh_CN.md#section-3) 指定各自的位置。

## Getkey

`Getkey` 不等待输入。没有按键时结果为 0，按住一个键可能在连续多次读取时得到同一个非零值。若一次判断要用到多个键码，先把一次读取的结果存入变量，以免在判断之间读到另一个键。

| 按键 | 键码 |
| --- | --- |
| [[key:F1]]  [[key:F2]]  [[key:F3]]  [[key:F4]]  [[key:F5]]  [[key:F6]] | 79、69、59、49、39、29 |
| [[key:LEFT]]  [[key:RIGHT]] | 38、27 |
| [[key:UP]]  [[key:DOWN]] | 28、37 |
| [[key:EXIT]]  [[key:EXE]] | 47、31 |

下例先等启动程序时按下的键释放，再等待新按键。`K` 保留本次读到的非零键码。

```basic
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
K◢
```

## Locate

```text
Locate column,row,item
```

文本屏有 21 列、7 行。左上角是 `(1,1)`，先写列，再写行。`item` 可以是字符串、数值或数值表达式。`Locate` 只改写输出项占用的位置。用 `9` 覆盖 `10` 时，如果只写一个字符，原先的 `0` 仍在第二列。

`ClrText` 清除整个文本屏。只更新一个字段时，可以先在字段内写入空格。图形屏上的 [Text](basic-12-graphics.zh_CN.md#section-2) 以像素定位，先写行。

## 按一次键计一次数

```basic
ClrText
0→N
Locate 1,1,"LEFT -   RIGHT +"
Do
Locate 1,3,"         "
Locate 1,3,N
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
K=38⇒N-1→N
K=27⇒N+1→N
LpWhile K≠47
```

按 [[key:LEFT]] 减一，[[key:RIGHT]] 加一，[[key:EXIT]] 退出。每轮开头擦除旧读数，随后等按键释放。把等待释放的循环移到整个程序的开头，长按方向键就可以连续计数。
