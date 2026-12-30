# 2. 词法分析

Python 程序由语法分析器读取。输入语法分析器的是词法分析器生成的词法单元流。本章规定源字符如何组成逻辑行，如何从中识别名称、字面值、运算符和分隔符。

<a id="section-1"></a>

## 2.1. 行结构

```text
newline ::= LF | CR LF | CR
```

逻辑行由一个或多个物理行按显式或隐式拼接规则组成。逻辑行的结束由词法单元 `NEWLINE` 表示。除非语法允许出现 `NEWLINE`，语句不能跨越逻辑行边界。

物理行以 LF、CRLF 或 CR 结束。文件末尾也是最后一个物理行的隐式终止符。字符串外的 `#` 引入注释，注释到物理行末尾结束。只含空白或注释的逻辑行不产生 `NEWLINE`。

圆括号、方括号、花括号内的表达式可以分成多个物理行，不必使用反斜杠。续行可以包含注释，也可以为空，行首空白不参与缩进计算。显式拼接则要求行尾的反斜杠紧接换行符，其后不能有空格或注释。

```python
total = (12 +  # first day
         18)
if total:
    print(total)
```

逻辑行开头的空白符决定该行的缩进层级。缩进层级用栈记录。读入第一行之前，栈中只有一个零值，且不会被弹出。

若当前行的缩进量等于栈顶的值，则不生成缩进标记。若大于栈顶的值，则把新值压入栈并生成一个 `INDENT`。若小于栈顶的值，则它必须等于栈中某个值。逐个弹出大于该值的项，每弹出一项就生成一个 `DEDENT`。文件结束时，栈中每个非零值各生成一个 `DEDENT`。

```python
for i in range(3):
    if i:
        print(i,
              i * i)
    print("step")
print("done")
```

各逻辑行的有效缩进依次是 0、4、8、4 和 0。第四个物理行接续尚未写完的调用，行首空格只用于对齐。`"step"` 输出三次。最后一行已经退出条件分支和循环，只执行一次。

以下给出一个语句组的词法单元序列。`NAME` 和 `NUMBER` 后的括号标明源码中的拼写。`INDENT` 与 `DEDENT` 由相邻逻辑行的缩进关系决定。

```text
if x:
    x += 1
y = x

"if" NAME(x) ":" NEWLINE
INDENT NAME(x) "+=" NUMBER(1) NEWLINE
DEDENT NAME(y) "=" NAME(x) NEWLINE
ENDMARKER
```

```python
def first_even(values):
    for x in values:
        if x % 2 == 0:
            return x
    return None

print(first_even([1, 3, 8]))
```

这里 `return x` 的行首有 12 个空格，`return None` 只有 4 个。相邻的两条语句之间产生两个 `DEDENT`，分别结束 `if` 和 `for` 的语句组。`print` 又退回到零，结束函数体。

<a id="section-2"></a>

## 2.2. 标识符和关键字

```text
identifier ::= (letter | "_") (letter | digit | "_")*
letter     ::= "a"..."z" | "A"..."Z"
digit      ::= "0"..."9"
```

以上是机内编辑器所用的标识符。名称区分大小写。下列名称为保留字，不能用作普通标识符。拼写必须与此处完全一致。

```text
False  None    True    and     as      assert   break
class  continue def    del     elif    else     except
finally for    from    global  if      import   in
is     lambda  nonlocal not    or      pass     raise
return try     while   with    yield
```

关键字必须是一个完整的词法单元。`for2` 与 `is_ready` 都是合法名称。`x not in s` 中的 `not` 与 `in` 之间需要分隔，去掉空格会得到单个标识符 `notin`。`list`、`print` 等名称按普通名称查找规则指向内置对象。可以给它们赋值，赋值将改变该作用域中后续查找的结果。

`async` 和 `await` 可用作普通标识符。解释器不支持 `async def` 语句。

连续的标识符字符组成单个词法单元。例如 `notin` 是一个名称，`not in` 则是两个关键字，在比较表达式中合成一次运算。`x1` 是一个名称，`x 1` 是两个词法单元。`obj.class` 不能表示名为 `class` 的属性，因为点后的语法位置要求一个标识符。属性名称保存在字符串中时，使用内置函数 [getattr](python-11-builtins.zh_CN.md#api-getattr) 读取。

<a id="section-3"></a>

## 2.3. 字符串和字节串

字符串字面值是用单引号或双引号括起来的文本。用来开始字面值的引号也用来终止它。两种引号的选择不影响解析结果。三引号字符串允许出现未转义的换行符，并保留这些换行符。相邻的字符串字面值在编译时拼接。

转义序列 `\n`、`\t` 和 `\\` 分别表示换行、制表符和反斜杠。前缀 `r` 表示原始字符串，前缀 `b` 表示字节串。

```python
print("a" "b" == "ab")
print(len("\n"), len(r"\n"))
print(b"A"[0])  # 65
```

格式化字符串字面值（`f"..."`）不可用。替换字段由 [str.format](python-12-methods.zh_CN.md#api-str.format) 处理，例如 `"x={}".format(x)`。

引号内的 `#` 是普通字符。用反斜杠可转义作为定界符的引号。转义序列 `\x41` 恰好读取两位十六进制数字。要表示反斜杠和字母 `n` 两个字符，可写 `"\\n"` 或 `r"\n"`。原始字符串仍需要一个未转义的结束引号，因而末尾不能只有一个反斜杠。

```python
print("a#b", "\x41", "a\"b")
print(len(b"\x00A"), b"\x00A"[1])
print("label" "42", "label" + str(42))
```

零字节也是数据的一部分，计入长度。最后一行两次构造相同的文本，前者将相邻字面值合并，后者在运行时执行加法。

**字面值拼接**　只有相邻的同类字面值才会在编译时拼接。字符串可以跨越括号内的注释和物理行边界。字节串与字符串不能相邻拼接，`b"A" "B"` 引发 `SyntaxError`。变量参与拼接时需要显式运算符。

```python
prompt = ("Time "  # first part
          "(ms)")
print(prompt)        # Time (ms)
print(b"A" b"B")     # b'AB'
```

| 源码 | 长度 | 第一个元素 |
| --- | --- | --- |
| `"A\n"` | 2 | `"A"` |
| `r"A\n"` | 3 | `"A"` |
| `b"A\n"` | 2 | `65` |
| `"\x41"` | 1 | `"A"` |

<a id="section-4"></a>

## 2.4. 数字字面值

```text
integer   ::= decimal | binary | octal | hexadecimal
decimal   ::= digit+
binary    ::= ("0b" | "0B") ("0" | "1")+
octal     ::= ("0o" | "0O") ("0"..."7")+
hexadecimal ::= ("0x" | "0X") hexdigit+
hexdigit  ::= digit | "a"..."f" | "A"..."F"
exponent  ::= ("e" | "E") ["+" | "-"] digit+
point     ::= digit+ "." digit* | "." digit+
float     ::= point [exponent] | digit+ exponent
imaginary ::= (digit+ | float) ("j" | "J")
```

二、八、十六进制整数分别以前缀 `0b`、`0o`、`0x` 开头。虚数字面值产生实部为零的复数。正负号是运算符，因此 `-2**2` 的值为 `-4`。

有小数点的数是浮点字面值，即使小数点后没有数字。指数也可直接跟在十进制整数后，如 `2e3`。指数的正负号属于字面值，首位数字前的正负号仍是单独的词法单元。后缀 `j` 必须紧跟数字，因此 `3 + 4j` 由实数字面值、加号和虚数字面值组成。

数字字面值中不能插入下划线。`1_000` 和 `0xA_F` 均引发 `SyntaxError`，相应的字面值为 `1000` 和 `0xAF`。

前导零不改变进制。`012` 表示十进制的 12，`0o12` 表示八进制的 12。为兼容桌面 Python 3，十进制整数应省去多余的前导零。

小数点只需一侧有数字。`.25`、`0.25`、`25e-2` 都生成浮点数。指数中的符号是数字的一部分，`1e-3` 是单个词法单元。虚数后缀也须紧接数字，`2j` 表示虚部为 2 的数，`2 * j` 则查找名为 `j` 的对象并执行乘法。`3+2j` 有三个词法单元。

<a id="section-5"></a>

## 2.5. 运算符和分隔符

当相邻字符可以组成多个合法的词法单元时，取尽可能长的一项。例如，`a**b` 中的 `**` 是单个运算符。各运算符的结合方式见[表达式](python-05-expressions.zh_CN.md)。

运算符中既有单个标点，又有相邻标点组成的词法单元。`//` 是向下取整除法，`#` 才引入注释。`not in` 和 `is not` 是分别由两个关键字组成的比较运算符。

```text
+   -   *   **   /   //   %
<<  >>  &   |    ^   ~
<   >   <=  >=   ==  !=
```

定界符划分语法成分。逗号可用于分隔实参，也可以组成表达式列表。冒号可以引入语句组、分隔键和值、分隔切片边界或引入形参注解。以下还列出赋值、增强赋值和返回值注解使用的符号。

```text
(   )   [   ]   {   }   ,   :   .   ;   @   ->
=   +=  -=  *=  /=  //= %=  **=
<<= >>= &=  |=  ^=
```

连续三个点号 `...` 表示省略号对象。解释器不支持赋值表达式 `:=`。
