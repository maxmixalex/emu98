# 2. 词法分析

Python 程序将由一个*解析器*来读取。输入解析器的是[词元](python-glossary.zh_CN.md#section-6)的流，由*词法分析器* (或称*分词器*) 生成。本章将介绍词法分析器是如何产生词元的。

计算器可编辑的源字符见[文件约定](python-01-files.zh_CN.md#section-2)。以下示例中的中文注释只用于说明，输入时可省略。

<a id="section-1"></a>

## 2.1. 行结构

Python 程序可以拆分为多个*逻辑行*。

**逻辑行**

逻辑行的结束由词元 `NEWLINE` 表示。除非语法允许 `NEWLINE` (举例来说，在复合语句中的多个语句之前) 否则语句不能跨越逻辑行边界。逻辑行由一条或多条*物理行*根据显式或隐式的*行连接*规则构造而成。

**物理行**

物理行是一系列字符，以以下任一换行序列结束：

- 使用 ASCII LF (linefeed) 的 Unix 形式，

- 使用 ASCII 序列 CR LF (return 加 linefeed) 的 Windows 形式，

- 使用 ASCII CR (return) 字符的 'Classic Mac OS' 形式。

无论平台如何，这些序列中的每一个都会被替换为单个ASCII LF（换行）字符。（即使在[字符串字面量](python-02-lexical.zh_CN.md#section-3)中也是如此。）每一行可以使用这些序列中的任何一个；它们在文件内部不需要保持一致。

输入的结束也作为最后一个物理行的隐式终止符。

形式上：

```text
newline ::= <ASCII LF> | <ASCII CR> <ASCII LF> | <ASCII CR>
```

**注释**

注释以井号 (`#`) 开头，在物理行末尾截止。字符串字面量内的井号不引入注释。除非应用隐式行拼接规则，否则，注释代表逻辑行结束。句法不解析注释。

**显式拼接行**

一个物理行以不属于字符串字面量或注释的反斜杠结尾时，它与下一行拼接为一个逻辑行。反斜杠及随后的换行符被移除。例如：

```text
if 1900 < year < 2100 and 1 <= month <= 12 \
   and 1 <= day <= 31 and 0 <= hour < 24 \
   and 0 <= minute < 60 and 0 <= second < 60:   # 看来是个有效的日期
        return 1
```

以反斜杠结尾的行不能包含注释。反斜杠不能用于延续注释内容。除字符串字面量之外，反斜杠不能用于延续标记（即非字符串字面量的标记不能通过反斜杠拆分到物理行的下一行）。在字符串字面量之外的行中，反斜杠出现在其他位置是非法的。

**隐式拼接行**

圆括号、方括号、花括号内的表达式可以分成多个物理行，不必使用反斜杠。例如：

```text
month_names = ['Januari', 'Februari', 'Maart',      # 这些是
               'April',   'Mei',      'Juni',       # 一年之中
               'Juli',    'Augustus', 'September',  # 各个月份的
               'Oktober', 'November', 'December']   # 荷兰语名称
```

隐式行拼接可含注释；后续行的缩进并不重要；还支持空的后续行。隐式拼接行之间没有 NEWLINE 标记。三引号字符串支持隐式拼接行（见下文），但不支持注释。

只含空格、制表符、换页符或注释的逻辑行不产生 `NEWLINE` 词元。

```python
total = (12 +  # first day
         18)
if total:
    print(total)
```

**缩进**

逻辑行开头的空白符（空格符和制表符）用于计算该行的缩进层级，决定语句组块。

连续行的缩进级别使用一个栈来生成 `INDENT` 和 `DEDENT` 标记，规则如下。

在读入文件的第一行前，把零压入栈中。这个值不会弹出。栈中的数从栈底到栈顶严格递增。每个逻辑行开头都要把该行的缩进量和栈顶的数进行比较。

若当前行的缩进量等于栈顶的值，则不生成缩进标记。若大于栈顶的值，则把新值压入栈并生成一个 `INDENT`。若小于栈顶的值，则它必须等于栈中某个值。逐个弹出大于该值的项，每弹出一项就生成一个 `DEDENT`。文件结束时，栈中每个非零值各生成一个 `DEDENT`。

下面的 Python 代码缩进示例虽然正确，但含混不清：

```text
def perm(l):
        # 计算由 l 的所有排列组成的列表
    if len(l) <= 1:
                  return [l]
    r = []
    for i in range(len(l)):
             s = l[:i] + l[i+1:]
             p = perm(s)
             for x in p:
              r.append(l[i:i+1] + x)
    return r
```

下例展示了多种缩进错误：

```text
 def perm(l):                       # 错误：第一行有缩进
for i in range(len(l)):             # 错误：没有缩进
    s = l[:i] + l[i+1:]
        p = perm(l[:i] + l[i+1:])   # 错误：非预期的缩进
        for x in p:
                r.append(l[i:i+1] + x)
            return r                # 错误：不一致的缩进
```

（实际上，解析器可以识别前三个错误；只有最后一个错误由词法分析器识别。`return r` 的缩进无法匹配从栈里移除的缩进层级。）

```python
for i in range(3):
    if i:
        print(i,
              i * i)
    print("step")
print("done")
```

各逻辑行的有效缩进依次是 0、4、8、4 和 0。第四个物理行接续尚未写完的调用，行首空格只用于对齐。`"step"` 输出三次。最后一行已经退出条件分支和循环，只执行一次。

**标记间的空白字符**

除非是在逻辑行的开头或字符串字面值中，空格符、制表符和换页符可以交替使用来分隔词元：

```text
whitespace ::= ' ' | tab | formfeed
```

两个词元之间仅在它们的拼接可能被解读为另一个不同的标记时才需要使用空白符。例如，`ab` 是一个词元，而 `a b` 是两个词元。不过，`+a` 和 `+ a` 都将产生两个词元，`+` 和 `a`，因为 `+a` 不是一个有效的词元。

**结束标记**

在非交互输入结束时，词法分析器将生成一个 `ENDMARKER` 词元。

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

这里 `return x` 的行首有 12 个空格，`return None` 只有 4 个。相邻的两条语句之间产生两个 `DEDENT`，分别结束 [`if`](python-07-flow.zh_CN.md#section-1) 和 [`for`](python-07-flow.zh_CN.md#section-2) 的语句组。[`print`](python-11-builtins.zh_CN.md#api-print) 又退回到零，结束函数体。

<a id="section-2"></a>

## 2.2. 标识符和关键字

机内编辑器可输入的名称由以下字符组成：

- 大写和小写字母 (`A-Z` 和 `a-z`)。

- 下划线 (`_`)。

- 数字 (`0` 至 `9`)，但不能作为第一个字符。

名称至少包含一个字符，大小写敏感。

```text
identifier ::= (letter | "_") (letter | digit | "_")*
letter     ::= "a"..."z" | "A"..."Z"
digit      ::= "0"..."9"
```

以下名称被用作该语言的保留字或*关键字*，不能用作普通标识符。它们的拼写必须与此处完全一致：

```text
False  None    True    and     as      assert   break
class  continue def    del     elif    else     except
finally for    from    global  if      import   in
is     lambda  nonlocal not    or      pass     raise
return try     while   with    yield
```

关键字必须是一个完整的词法单元。`for2` 与 `is_ready` 都是合法名称。`x not in s` 中的 `not` 与 `in` 之间需要分隔，去掉空格会得到单个标识符 `notin`。[`list`](python-11-builtins.zh_CN.md#api-list)、[`print`](python-11-builtins.zh_CN.md#api-print) 等名称按普通名称查找规则指向内置对象。可以给它们赋值，赋值将改变该作用域中后续查找的结果。

`async` 和 `await` 可用作普通标识符。解释器不支持 `async def` 语句。

连续的标识符字符组成单个词法单元。例如 `notin` 是一个名称，`not in` 则是两个关键字，在比较表达式中合成一次运算。`x1` 是一个名称，`x 1` 是两个词法单元。`obj.class` 不能表示名为 [`class`](python-07-flow.zh_CN.md#section-5) 的属性，因为点后的语法位置要求一个标识符。属性名称保存在字符串中时，使用内置函数 [getattr](python-11-builtins.zh_CN.md#api-getattr) 读取。

<a id="section-3"></a>

## 2.3. 字符串和字节串

字符串字面量是用单引号 (`'`) 或双引号 (`"`) 括起来的文本。例如：

```text
"spam"
'eggs'
```

用于开始字面量的引号也用于终止它，因此字符串字面量只能包含另一个引号（除非使用转义序列，见下文）。例如：

```text
'Say "Hello", please.'
"Don't do that!"
```

除了这个限制外，引号字符 (`'` 或 `"`) 的选择不影响字面量的解析方式。

在字符串字面量内部，反斜杠 (`\`) 字符引入了一个*转义序列*，其特殊含义取决于反斜杠后面的字符。例如，`\"` 表示双引号字符，并且*不*结束字符串：

```pycon
>>> print("Say \"Hello\" to everyone!")
Say "Hello" to everyone!
```

**三引号字符串**

字符串也可以用三组匹配的单引号或双引号括起来。这些通常被称为三引号字符串：

```text
"""这是一个三引号字符串。"""
```

也允许使用未转义的新行，并且会保留：

```text
'''这个三引号字符串
在下一行继续。'''
```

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

**字面值拼接**　只有相邻的同类字面值才会在编译时拼接。字符串可以跨越括号内的注释和物理行边界。字节串与字符串不能相邻拼接，`b"A" "B"` 引发 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)。变量参与拼接时需要显式运算符。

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

`NUMBER` 标记表示数字字面量，共有三种类型：整数、浮点数和虚数。

```text
NUMBER ::= integer | float | imaginary
```

数字字面量不包含符号；像 `-1` 这样的短语实际上是由一元运算符 '`-`' 和字面量 `1` 组成的表达式。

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

整数可以分别使用前缀 `0b`、`0o` 和 `0x` 指定为二进制（基数 2）、八进制（基数 8）或十六进制（基数 16）。十六进制数字 10 到 15 用字母 `A`-`F` 表示，大小写不敏感。例如：

```text
0b100110111
0o177
0o377
0xdeadbeef
```

浮点（float）字面量，例如 `3.14` 或 `1.5`，表示[实数的近似值](python-12-methods.zh_CN.md#section-11)。

它们由整数部分和小数部分组成，每个部分均由十进制数字构成。两部分由小数点 `.` 分隔：

```text
2.71828
4.0
```

不同于整数字面值，允许带前导零。例如，`077.010` 是合法的，并表示与 `77.01` 相同的数值。

整数部分或小数部分可以为空，但不能同时为空。例如：

```text
10.  # (等同于 10.0)
.001  # (等同于 0.001)
```

整数部分和小数部分之后可以选择性地跟随一个*指数部分*：字母 `e` 或 `E`，后面跟一个可选的符号 `+` 或 `-`，以及一个格式与整数和小数部分相同的数字。这里的 `e` 或 `E` 表示"乘以10的...次幂":

```text
1.0e3  # (代表 1.0×10³, or 1000.0)
1.166e-5  # (代表 1.166×10⁻⁵, or 0.00001166)
6.02214076e+23  # (代表 6.02214076×10²³ 或 602214076000000000000000)
```

对于仅包含整数部分和指数部分的浮点字面量，小数点可以省略：

```text
1e3  # (等同于 1.e3 和 1.0e3)
0e0  # (等同于 0)
```

Python 拥有[复数](python-12-methods.zh_CN.md#section-11)对象，但没有直接的复数字面量。相反，*虚数字面量*表示实部为零的复数。

例如，在数学中，复数 3+4.2*`i`* 被写作实数 3 加上虚数 4.2*`i`*。Python 使用类似的语法，只是虚数单位写作 `j` 而非 *`i`*:

```text
3+4.2j
```

这是一个由整数字面量 `3`、运算符 '`+`' 和虚数字面量 `4.2j` 组成的表达式。由于这是三个独立的词法单元，它们之间允许存在空白符：

```text
3 + 4.2j
```

`j` 前面的数字部分与浮点字面量的语法规则相同。因此，以下是有效的虚数字面量：

```text
4.2j
3.14j
10.j
.001j
1e4j
3.14e-10j
3.141593j
```

数字字面值中不能插入下划线。`1_000` 和 `0xA_F` 均引发 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)，相应的字面值为 `1000` 和 `0xAF`。

前导零不改变进制。`012` 表示十进制的 12，`0o12` 表示八进制的 12。为兼容桌面 Python 3，十进制整数应省去多余的前导零。

小数点只需一侧有数字。`.25`、`0.25`、`25e-2` 都生成浮点数。指数中的符号是数字的一部分，`1e-3` 是单个词法单元。虚数后缀也须紧接数字，`2j` 表示虚部为 2 的数，`2 * j` 则查找名为 `j` 的对象并执行乘法。`3+2j` 有三个词法单元。

<a id="section-5"></a>

## 2.5. 运算符和分隔符

通常，*运算符*用于组合[表达式](python-05-expressions.zh_CN.md)，而*定界符*则用于其他用途。然而，这两类标记之间并没有明确、正式的区分标准。

Python 中的部分运算符 (如 `and`、`or` 和 `not in`) 是使用[关键字](python-02-lexical.zh_CN.md#section-2)词元而非"符号"（运算符词元）。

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
