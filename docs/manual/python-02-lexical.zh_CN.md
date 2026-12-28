# 2. 词法分析

```text
identifier ::= (letter | "_") (letter | digit | "_")*
integer    ::= decimal | binary | octal | hexadecimal
float      ::= pointfloat [exponent] | decimal exponent
exponent   ::= ("e" | "E") ["+" | "-"] digit+
comment    ::= "#" non_newline*
```

## 标识符与缩进

区分大小写。使用字母、数字和下划线，首字符不能是数字。保留字不能用作名称。引号外的 `#` 引出行尾注释。

复合语句头以冒号结束。子块使用一致的缩进，退回外层缩进时子块结束。建议每层 4 个空格。圆括号、方括号或花括号内可以自然换行。

```python
points = [2, 3,
          5, 7]
if points:
    print(sum(points))  # 17
```

## 常量写法

| 类型 | 举例 | 说明 |
| --- | --- | --- |
| int | `10`　`0b1010`　`0o12`　`0xA` | 均为十进制 10 |
| float | `1.5`　`2e-3` | 小数与科学记数 |
| bool | `True`　`False` | 真和假 |
| str | `'ABC'`　`"ABC"` | 单引号或双引号，三引号允许跨行 |
| None | `None` | 表示没有值的单例 |

反斜杠开始转义。`\n` 表示换行，`\t` 表示制表符，`\\` 表示反斜杠本身。

## 逻辑行

圆括号、方括号与花括号内部允许隐式续行，换行不会终止语句。物理行末尾的反斜杠把下一行接到本行。仅逻辑行开头的空格参与缩进计算。

```python
total = (10 + 20
         + 30)
print("total={}".format(total))
```

实测解释器会对 f 字符串和命名表达式（`:=`）引发 `SyntaxError`。可改用 `str.format` 并单独赋值。

[目录](python.zh_CN.md)　[‹ 源文件与执行环境](python-01-files.zh_CN.md)　[数据模型与容器 ›](python-03-collections.zh_CN.md)
