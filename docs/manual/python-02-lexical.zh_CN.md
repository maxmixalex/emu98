# 2. 词法分析

词法分析器将源文件分解为词法单元。解析器所见的语句边界由逻辑行决定。

<a id="section-1"></a>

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

文件开头的缩进栈只有 0。缩进增加时，新宽度入栈。缩进减少时，逐个移去栈顶宽度，直至回到此前的某一级。落在前两级之间的新宽度不能用于结束代码块。文件结束时，尚未结束的缩进块依次结束。

```python
for i in range(3):
    if i:
        print(i,
              i * i)
    print("step")
print("done")
```

各逻辑行的有效缩进依次是 0、4、8、4 和 0。第四个物理行接续尚未写完的调用，行首空格只用于对齐。`"step"` 输出三次。最后一行已经退出条件分支和循环，只执行一次。

<a id="section-2"></a>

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

关键字必须是一个完整的词法单元。`for2` 与 `is_ready` 都是合法名称。`x not in s` 中的 `not` 与 `in` 之间需要分隔，去掉空格会得到单个标识符 `notin`。`list`、`print` 等名称按普通名称查找规则指向内置对象。可以给它们赋值，赋值将改变该作用域中后续查找的结果。

OS 3.50 允许把 `async` 和 `await` 用作普通名称。`async def` 声明会引发 `SyntaxError`。若函数需要逐项提供结果，可使用 [yield](python-08-functions.zh_CN.md#section-6)，由调用方依次请求各项。

<a id="section-3"></a>

## 2.3. 字符串和字节串

单引号和双引号界定字符串。三引号允许字面换行。转义序列 `\n`、`\t` 和 `\\` 分别表示换行、制表和反斜杠。前缀 `r` 保留反斜杠，前缀 `b` 创建字节串。相邻字符串字面值在编译时拼接。

```python
print("a" "b" == "ab")
print(len("\n"), len(r"\n"))
print(b"A"[0])  # 65
```

**版本说明**　3.50 和 3.71 不接受 `f"..."`。可用 `"x={}".format(x)` 进行替换。

引号内的 `#` 是普通字符。用反斜杠可转义作为定界符的引号。转义序列 `\x41` 恰好读取两位十六进制数字。要表示反斜杠和字母 `n` 两个字符，可写 `"\\n"` 或 `r"\n"`。原始字符串仍需要一个未转义的结束引号，因而末尾不能只有一个反斜杠。

```python
print("a#b", "\x41", "a\"b")
print(len(b"\x00A"), b"\x00A"[1])
print("label" "42", "label" + str(42))
```

零字节也是数据的一部分，计入长度。最后一行两次构造相同的文本，前者将相邻字面值合并，后者在运行时执行加法。

<a id="section-4"></a>

## 2.4. 数字字面值

```text
integer   ::= decimal | binary | octal | hexadecimal
exponent  ::= ("e" | "E") ["+" | "-"] digit+
point     ::= digit+ "." digit* | "." digit+
float     ::= point [exponent] | digit+ exponent
imaginary ::= (digit+ | float) ("j" | "J")
```

二、八、十六进制整数分别以前缀 `0b`、`0o`、`0x` 开头。虚数字面值产生实部为零的复数。正负号是运算符，因此 `-2**2` 的值为 `-4`。

有小数点的数是浮点字面值，即使小数点后没有数字。指数也可直接跟在十进制整数后，如 `2e3`。指数的正负号属于字面值，首位数字前的正负号仍是单独的词法单元。后缀 `j` 必须紧跟数字，因此 `3 + 4j` 由实数字面值、加号和虚数字面值组成。

机内数值字面值不接受数字分隔符。在 OS 3.50 上，`1_000` 与 `0xA_F` 都引发 `SyntaxError`，应写成 `1000` 和 `0xAF`。下划线仍可用于 `max_count` 这样的名称中。

<a id="section-5"></a>

## 2.5. 运算符和分隔符

当相邻字符可以组成多个合法的词法单元时，取尽可能长的一项。例如，`a**b` 中的 `**` 是单个运算符。各运算符的结合方式见[表达式](python-05-expressions.zh_CN.md)。
