# 字符串函数

字符串实参可用引号内的文字或 Str 变量。位置从 1 开始，按计算器字符计数。除显式写入目标的命令外，函数返回新值，保留原串。

## Str

`Str n`　数据访问　fx-9860GII / fx-9860GIII

访问第 n 个字符串存储区。赋值会替换原串。n 是 1 到 20 的整数，不能把数值直接写入字符串变量。

```basic
"ABC"->Str 1:Str 1◢
```

## StrLen

`StrLen(s)`　函数　fx-9860GII / fx-9860GIII

返回字符数。结果与显示宽度可能不同。需要一个字符串，数值表达式须先转为文字。

```basic
StrLen("AB-CD")◢
```

## StrLeft

`StrLeft(s,n)`　函数　fx-9860GII / fx-9860GIII

从左端取 n 个字符，返回新的字符串，原串不变。n 为 0 到 9999 的整数。例中得到 AB。

```basic
StrLeft("AB123",2)◢
```

## StrRight

`StrRight(s,n)`　函数　fx-9860GII / fx-9860GIII

从右端取 n 个字符，按原来的次序返回字符串。n 为 0 到 9999 的整数。例中得到 123。

```basic
StrRight("AB123",3)◢
```

## StrMid

`StrMid(s,start[,length])`　函数　fx-9860GII / fx-9860GIII

从第 start 个字符开始取 length 个字符，返回子串。省略长度时一直取到末尾。首字符的位置是 1，start 使用 0 到 9999 范围内的整数。例中从第三位取到末尾。

```basic
StrMid("AB123",3)◢
```

## StrSrc

`StrSrc(s,part[,start])`　函数　fx-9860GII / fx-9860GIII

在 s 中从 start 开始查找 part，省略 start 时从首字符开始。返回第一次匹配在原串中的位置，未找到时返回 0。start 为 0 到 9999 的整数。例中从第二位开始，找到第四位的 A。

```basic
StrSrc("ABCA","A",2)◢
```

## StrCmp

`StrCmp(a,b)`　函数　fx-9860GII / fx-9860GIII

按字符编码比较两个字符串。首串在前、相等、在后分别返回 -1、0、1。两个实参都必须是字符串。

```basic
StrCmp("A","B")◢
```

## StrJoin

`StrJoin(a,b)`　函数　fx-9860GII / fx-9860GIII

把字符串 b 接在 a 的右端。需要两个字符串。连接结果占用新的字符串空间。

```basic
StrJoin("12"," KM")◢
```

## `+`

`a+b`　连接运算符　fx-9860GII / fx-9860GIII

当两侧都是字符串时返回连接结果。数值和字符串不能直接混合相加。

```basic
"AB"+"CD"->Str 1:Str 1◢
```

## StrUpr

`StrUpr(s)`　函数　fx-9860GII / fx-9860GIII

返回字母转换为大写后的字符串。需要一个字符串，数字字符原样保留。

```basic
StrUpr("Ab2")◢
```

## StrLwr

`StrLwr(s)`　函数　fx-9860GII / fx-9860GIII

返回字母转换为小写后的字符串。需要一个字符串，不能将数值变量直接用作参数。

```basic
StrLwr("Ab2")◢
```

## StrInv

`StrInv(s)`　函数　fx-9860GII / fx-9860GIII

将一个字符串的字符次序反转。缺少字符串参数时无效。例中得到 CBA。

```basic
StrInv("ABC")◢
```

## StrRotate

`StrRotate(s[,n])`　函数　fx-9860GII / fx-9860GIII

循环移动字符串。n 为 -9999 到 9999 的整数，正数向左，负数向右，省略时左移一位。移出的字符从另一端补入，结果长度不变。例中得到 BCDA。

```basic
StrRotate("ABCD",1)◢
```

## StrShift

`StrShift(s[,n])`　函数　fx-9860GII / fx-9860GIII

将字符串移动 n 个字符，丢弃移出的部分，返回余下的子串。n 为 -9999 到 9999 的整数，正数向左，负数向右，省略时左移一位。

```basic
StrShift("ABCD",-1)◢
```

## Exp

`Exp(s)`　函数　fx-9860GII / fx-9860GIII

将字符串作为表达式求值，返回计算结果。变量使用调用时的值。无法解析或存在除零等错误的表达式会中止计算。

```basic
Exp("12")◢
```

## Exp>Str

`Exp>Str(formula,dest)`　语句，无返回值　fx-9860GII / fx-9860GIII

把已定义的图形或递推公式转为文字，覆盖指定 Str 变量。目标须为字符串变量。先在 GRAPH 定义 Y1。`\x{F937}` 包含左括号，`\Y ` 选择图形函数。

```basic
\x{F937}\Y 1,Str 1):Str 1◢
```
