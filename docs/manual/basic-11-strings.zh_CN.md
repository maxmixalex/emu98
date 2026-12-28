# 11. 字符串操作

```text
string_var ::= "Str" number
string     ::= '"' character* '"' | string_var | string_function
```

`Str 1` 至 `Str 20` 是独立的字符串存储区。字符串用双引号括起。下例以第 2 个字符起的 3 个字符构成 BCD，再拼接叹号。

```basic
"ABCDE"→Str 1
StrMid(Str 1,2,3)+"!"→Str 2
Str 2◢
```

## 字符串函数

下表 s、t 为字符串，i 从 1 开始计数，n 表示字符数。

| 函数 | 返回值 |
| --- | --- |
| `StrJoin(s,t)`　`s+t` | 将 t 接在 s 之后 |
| `StrLen(s)` | 长度 |
| `StrLeft(s,n)`　`StrRight(s,n)` | 开头或结尾的 n 个字符 |
| `StrMid(s,i,n)` | 位置 i 起的 n 个字符 |
| `StrSrc(s,t)` | 首次匹配位置，未找到为 0 |
| `StrCmp(s,t)` | 字符串相同时为 0 |
| `StrUpr(s)`　`StrLwr(s)` | 转大写、转小写 |
| `StrInv(s)` | 字符顺序反转 |

## StrSrc

`StrSrc(text,part)`　`StrSrc(text,part,start)`

从 start 指定的字符开始查找，省略时从 1 开始。结果始终相对原串首字符计数。无匹配返回 0。取子串前要先检查该值。

```basic
"AB-AB"→Str 1
StrSrc(Str 1,"AB",2)→P
If P>0
Then
StrMid(Str 1,P)→Str 2
Str 2◢
IfEnd
```

P 为 4。StrMid 省略长度时从 P 取到结尾，显示 AB。两个函数都不修改 Str 1。

## StrJoin

`StrJoin(a,b)` 与 `a+b` 返回按顺序连接的新字符串。字符串函数按计算器字符计数。调试器中的文件偏移按编码字节计数，两者不能混用。

[目录](basic.zh_CN.md)　[‹ 列表与矩阵](basic-10-arrays.zh_CN.md)　[绘图与坐标系 ›](basic-12-graphics.zh_CN.md)
