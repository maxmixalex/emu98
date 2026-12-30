# 11. 字符串操作

用双引号表示字符串常量。`Str 1` 至 `Str 20` 是独立的字符串存储区。把一个字符串赋给另一个存储区后，两处的内容可以分别修改。

## 字符串函数

函数按计算器字符计数，首字符的位置为 1。一个函数或命令记号在字符串中按一个字符计，即便它显示为多个字母。因此，`StrLen` 给出的长度与程序文件中占用的字节数可能不同。

| 表达式 | 结果 |
| --- | --- |
| `StrLen("A-107")` | 5 |
| `StrLeft("A-107",2)` | `"A-"` |
| `StrRight("A-107",3)` | `"107"` |
| `StrMid("A-107",3)` | `"107"` |
| `StrInv("A-107")` | `"701-A"` |

`StrLeft(s,n)` 和 `StrRight(s,n)` 从两端各取 `n` 个字符。`StrMid(s,i,n)` 从位置 `i` 起取子串，省略末参数时一直取到结尾。对固定宽度的字段，也可以先从指定位置取到末尾，再用 `StrLeft` 限定宽度。

```basic
"2026-12-30"→Str 1
StrLeft(StrMid(Str 1,6),2)→Str 2
Str 2◢
```

位置 6 是月份的第一位。内层调用返回 `"12-30"`，外层调用取出 `"12"`。`Str 1` 保留原值。

## StrSrc

```text
StrSrc(text,part[,start])
```

从 `start` 指定的位置开始查找 `part`，省略时从位置 1 开始。找到后返回首个匹配项在原串中的起始位置，未找到时返回 0。再次查找时可以把起点移到上次匹配项之后。

```basic
"A:17:OK"→Str 1
StrSrc(Str 1,":")→P
If P>0
Then StrSrc(Str 1,":",P+1)→Q
If Q>P+1
Then StrLeft(StrMid(Str 1,P+1),Q-P-1)→Str 2
Str 2◢
IfEnd
IfEnd
```

两个分隔符位于第 2 和第 5 个字符。它们之间的字段从 `P+1` 开始，长度为 `Q-P-1`，显示 `17`。第二个条件同时处理了找不到第二个分隔符和字段为空的情形。

## StrJoin

`StrJoin(a,b)` 与 `a+b` 按从左到右的顺序连接两个字符串。两个操作数都是字符串时，`+` 表示连接。例如 `"12"+"3"` 的结果是 `"123"`。要保存拼接结果，须把它赋给字符串变量。

```basic
"READY"→Str 1
StrJoin("STATUS: ",Str 1)→Str 2
Str 2◢
```

## StrCmp、StrUpr 和 StrLwr

`StrCmp(a,b)` 按计算器字符编码比较两串。相等时返回 0，`a` 排在 `b` 前面时返回 −1，后面时返回 1。因此相等性测试应写成 `StrCmp(a,b)=0`。

`StrUpr(s)` 和 `StrLwr(s)` 分别返回大写和小写形式。要忽略字母大小写，先把两串转换成同一种形式。例如 `StrCmp(StrUpr(Str 1),"YES")=0` 可接受 `"yes"`、`"Yes"` 或 `"YES"`。

## StrRotate 和 StrShift

`StrRotate(s,n)` 将移出的字符接到另一端。`StrShift(s,n)` 舍去移出的字符。正数向左，负数向右，省略 `n` 时向左移动一位。

| 表达式 | 结果 |
| --- | --- |
| `StrRotate("ABCDE",2)` | `"CDEAB"` |
| `StrRotate("ABCDE",-1)` | `"EABCD"` |
| `StrShift("ABCDE",2)` | `"CDE"` |
| `StrShift("ABCDE",-1)` | `"ABCD"` |

## Exp

`Exp(s)` 将字符串作为表达式求值。`Exp("12+3")` 得到数值 15，而 `"12+3"` 本身是四个字符。含变量的表达式使用调用时的变量值。字符串必须采用计算器可识别的表达式记号。
