# 2. 词法分析

[CASIO Python](python.zh_CN.md) » 2. 词法分析　|　[上一页](python-01-files.zh_CN.md)　|　[下一页](python-03-collections.zh_CN.md)

词法分析器将源文件分解为词法单元。解析器所见的语句边界由逻辑行决定。

## 2.1. 行结构

```text
line        ::= statement NEWLINE
indentation ::= INDENT statement+ DEDENT
```

物理行是以换行符结束的字符序列。文件末尾也结束最后一行。字符串外的 `#` 引入注释，注释到物理行末尾结束。只含空白或注释的行不会引起缩进层级变化。

圆括号、方括号或花括号尚未配对时，下一物理行继续同一逻辑行。续行的行首空白不参与缩进计算。行末的反斜杠也可以连接两行，此时反斜杠后不能再写注释。

```python
total = (12 +  # first day
         18)
if total:
    print(total)
```

每个逻辑行开头的空白确定缩进量。增加缩进产生一个 `INDENT`，减少缩进产生一个或多个 `DEDENT`。退回的层级必须与先前的某一层相同。

## 2.2. 标识符和关键字

```text
identifier ::= (letter | "_") (letter | digit | "_")*
letter     ::= "a"..."z" | "A"..."Z"
digit      ::= "0"..."9"
```

上式给出机内编辑器可输入的标识符。大小写有区别。下列关键字必须按所列形式拼写，不能用作普通名称。

```text
False  None    True    and     as      assert   break
class  continue def    del     elif    else     except
finally for    from    global  if      import   in
is     lambda  nonlocal not    or      pass     raise
return try     while   with    yield
```

## 2.3. 字符串和字节串

单引号和双引号界定字符串。三引号允许字面换行。转义序列 `\n`、`\t` 和 `\\` 分别表示换行、制表和反斜杠。前缀 `r` 保留反斜杠，前缀 `b` 创建字节串。相邻字符串字面值在编译时拼接。

```python
print("a" "b" == "ab")
print(len("\n"), len(r"\n"))
print(b"A"[0])  # 65
```

**版本说明**　3.50 和 3.71 不接受 `f"..."`。可用 `"x={}".format(x)` 进行替换。

## 2.4. 数字字面值

```text
integer   ::= decimal | binary | octal | hexadecimal
exponent  ::= ("e" | "E") ["+" | "-"] digit+
point     ::= digit+ "." digit* | "." digit+
float     ::= point [exponent] | digit+ exponent
imaginary ::= (digit+ | float) ("j" | "J")
```

二、八、十六进制整数分别以前缀 `0b`、`0o`、`0x` 开头。虚数字面值产生实部为零的复数。正负号是运算符，因此 `-2**2` 的值为 `-4`。

## 2.5. 运算符和分隔符

当相邻字符可以组成多个合法的词法单元时，取尽可能长的一项。例如，`a**b` 中的 `**` 是单个运算符。各运算符的结合方式见[表达式](python-05-expressions.zh_CN.md)。

[CASIO Python](python.zh_CN.md) » 2. 词法分析　|　[上一页](python-01-files.zh_CN.md)　|　[下一页](python-03-collections.zh_CN.md)
