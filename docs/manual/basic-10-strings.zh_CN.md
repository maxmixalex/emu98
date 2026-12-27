# 字符串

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

[目录](basic.zh_CN.md)　[‹ 列表与矩阵](basic-09-arrays.zh_CN.md)　[绘图与像素 ›](basic-11-graphics.zh_CN.md)
