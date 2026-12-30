# 字符串函数

## 长度和子串

`Str 1` 到 `Str 20` 分别保存字符串。`StrLen(s)` 按计算器字符计数，一个命令记号即使显示为若干个字母也只算一个字符。`StrLeft(s,n)` 和 `StrRight(s,n)` 分别取左端和右端的 n 个字符。`StrMid(s,p)` 从第 p 个字符取到末尾，首字符的位置是 1。

```basic
"AB-123"→Str 1
StrLeft(Str 1,2)◢
StrMid(Str 1,4)◢
```

结果是 `AB` 和 `123`。这两次调用都保留了原串。

## 搜索与连接

`StrSrc(s,part[,start])` 从 start 开始查找 part。起点默认为 1。成功时返回首个匹配项在原串中的位置，失败时返回 0。`StrJoin(a,b)` 将 b 接在 a 后面。

```basic
"SPEED:18"→Str 1
StrSrc(Str 1,":")→P
If P>0 And P<StrLen(Str 1)
Then StrMid(Str 1,P+1)→Str 2
StrJoin(Str 2," KM/H")◢
IfEnd
```

冒号在第 6 位。从下一位取出数值文字，再接上单位，就得到 `18 KM/H`。要把数值文字当作表达式求值，用 `Exp(Str 2)`。表达式中的变量取调用时的值。

## 比较与变换

`StrCmp(a,b)` 按字符编码比较。a 在 b 之前、相等、在 b 之后时分别返回 −1、0、1。`StrUpr` 和 `StrLwr` 将字母转为大写和小写。例如 `StrCmp(StrUpr(Str 1),"YES")=0` 也能匹配 `Yes`。

`StrRotate(s,n)` 把移出的字符接到另一端，`StrShift(s,n)` 将它们丢弃。正数向左移，负数向右移，默认左移一位。

```basic
StrRotate("ABCD",1)◢
StrShift("ABCD",-1)◢
```

两次输出分别是 `BCDA` 和 `ABC`。
