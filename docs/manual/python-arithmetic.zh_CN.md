# 3. Python 速览

下面的例子以是否显示提示符 (`>>>` 与 `...`) 区分输入与输出：输入例子中的代码时，要键入以提示符开头的行中提示符后的所有内容；未以提示符开头的行是解释器的输出。

本手册中的许多例子，甚至交互式命令都包含注释。Python 注释以 `#` 开头，直到该物理行结束。注释可以在行开头，或空白符与代码之后，但不能在字符串里面。字符串中的 # 号就是 # 号。注释用于阐明代码，Python 不解释注释，键入例子时，可以不输入注释。

```python
  # First comment
spam = 1  # Second comment
          # Third comment
text = "# This is a string, not a comment."
```

<a id="section-1"></a>

## 3.1. Python 用作计算器

解释器被作为一台简单的计算器：你可以键入一个表达式让它给出结果值。表达式语法很直观：运算符 `+`, `-`, `*` 和 `/` 可被用来执行算术运算；圆括号 (`()`) 可被用来进行分组。例如：

```pycon
>>> 2 + 2
4
>>> 50 - 5*6
20
>>> (50 - 5*6) / 4
5.0
>>> 8 / 5
1.6
```

整数 (如 `2`、`4`、`20`) 的类型是 [`int`](python-11-builtins.zh_CN.md#api-int)，带小数部分 (如 `5.0`、`1.6`) 的类型是 [`float`](python-11-builtins.zh_CN.md#api-float)。 本教程后半部分将介绍更多数字类型。

除法运算 (`/`) 总是返回浮点数。要对整数做*向下取整除法*，可使用 `//` 运算符；要计算余数你可以使用 `%`:

```pycon
>>> round(17 / 3, 5)
5.66667
>>> 17 // 3
5
>>> 17 % 3
2
>>> 5 * 3 + 2
17
```

Python 用 `**` 运算符计算乘方[^1]：

```pycon
>>> 5 ** 2
25
>>> 2 ** 7
128
```

等号 (`=`) 用于给变量赋值。 赋值后，下一个交互提示符的位置不显示任何结果：

```pycon
>>> width = 20
>>> height = 5 * 9
>>> width * height
900
```

如果变量未定义（即，未赋值），使用该变量会提示错误：

```pycon
>>> n
NameError: name 'n' is not defined
```

Python 全面支持浮点数；混合类型运算数的运算会把整数转换为浮点数：

```pycon
>>> 4 * 3.75 - 1
14.0
```

Python 还内置支持复数，后缀 `j` 或 `J` 用于表示虚数（例如 `3+5j`）。

<a id="section-2"></a>

## 3.2. 文本

除了数字 Python 还可以操作文本（由 [`str`](python-11-builtins.zh_CN.md#api-str) 类型表示，称为“字符串”）。这包括字符 "`!`", 单词 "`rabbit`", 名称 "`Paris`", 句子 "`Got your back.`" 等等 "`Yay! :)`"。 它们可以用成对的单引号 (`'...'`) 或双引号 (`"..."`) 来标示，结果完全相同[^2]。

```pycon
>>> 'spam eggs'
'spam eggs'
>>> "Paris rabbit got your back :)! Yay!"
'Paris rabbit got your back :)! Yay!'
>>> '1975'
'1975'
```

要标示引号本身，我们需要对它进行“转义”，即在前面加一个 `\`。或者，我们也可以使用不同类型的引号：

```pycon
>>> 'doesn\'t'
"doesn't"
>>> "doesn't"
"doesn't"
>>> '"Yes," they said.'
'"Yes," they said.'
>>> "\"Yes,\" they said."
'"Yes," they said.'
>>> '"Isn\'t," they said.'
'"Isn\'t," they said.'
```

在 Python shell 中，字符串定义和输出字符串看起来可能不同。 [`print()`](python-11-builtins.zh_CN.md#api-print) 函数会略去标示用的引号，并打印经过转义的特殊字符，产生更为易读的输出：

```pycon
>>> s = 'First line.\nSecond line.'
>>> s
'First line.\nSecond line.'
>>> print(s)
First line.
Second line.
```

如果不希望前置 `\` 的字符转义成特殊字符，可以使用*原始字符串*，在引号前添加 `r` 即可：

```pycon
>>> print('C:\this\name')
C:      his
ame
>>> print(r'C:\this\name')
C:\this\name
```

原始字符串还有一个微妙的限制：一个原始字符串不能以奇数个 `\` 字符结束。

字符串字面值可以跨越多行。 一种做法是使用三重引号: `"""..."""` 或 `'''...'''`。 行结束符会自动包括在字符串中，但可以通过在行尾添加 `\` 来避免此行为。在下面的例子中，开头的换行符将不会被包括：

```python
print("""\
Usage: thingy [OPTIONS]
     -h                        Display this usage message
     -H hostname               Hostname to connect to
""")
```

```text
Usage: thingy [OPTIONS]
     -h                        Display this usage message
     -H hostname               Hostname to connect to
```

字符串可以用 `+` 合并（粘到一起），也可以用 `*` 重复：

```pycon
>>> 3 * 'un' + 'ium'
'unununium'
```

相邻的两个或多个*字符串字面值* （引号标注的字符）会自动合并：

```pycon
>>> 'Py' 'thon'
'Python'
```

拼接分隔开的长字符串时，这个功能特别实用：

```pycon
>>> text = ('Put several strings within parentheses '
...         'to have them joined together.')
>>> text
'Put several strings within parentheses to have them joined together.'
```

这项功能只能用于两个字面值，不能用于变量或表达式：

```pycon
>>> prefix = 'Py'
>>> prefix 'thon'
SyntaxError: invalid syntax
>>> ('un' * 3) 'ium'
SyntaxError: invalid syntax
```

合并多个变量，或合并变量与字面值，要用 `+`:

```pycon
>>> prefix + 'thon'
'Python'
```

字符串支持*索引* （下标访问），第一个字符的索引是 0。单字符没有专用的类型，就是长度为一的字符串：

```pycon
>>> word = 'Python'
>>> word[0]
'P'
>>> word[5]
'n'
```

索引还支持负数，用负数索引时，从右边开始计数：

```pycon
>>> word[-1]
'n'
>>> word[-2]
'o'
>>> word[-6]
'P'
```

注意，-0 和 0 一样，因此，负数索引从 -1 开始。

除了索引操作，还支持切片。索引用来获取单个字符，而切片允许你获取子字符串：

```pycon
>>> word[0:2]
'Py'
>>> word[2:5]
'tho'
```

切片索引的默认值很有用；省略开始索引时，默认值为 0，省略结束索引时，默认为到字符串的结尾：

```pycon
>>> word[:2]
'Py'
>>> word[4:]
'on'
>>> word[-2:]
'on'
```

注意，输出结果包含切片开始，但不包含切片结束。因此，`s[:i] + s[i:]` 总是等于 `s`:

```pycon
>>> word[:2] + word[2:]
'Python'
>>> word[:4] + word[4:]
'Python'
```

对于使用非负索引的切片，如果两个索引都不越界，切片长度就是起止索引之差。例如， `word[1:3]` 的长度是 2。

索引越界会报错：

```pycon
>>> word[42]
IndexError: string index out of range
```

但是，切片会自动处理越界索引：

```pycon
>>> word[4:42]
'on'
>>> word[42:]
''
```

Python 字符串不能修改，是不可变的。因此，为字符串中某个索引位置赋值会报错：

```pycon
>>> word[0] = 'J'
TypeError: 'str' object does not support item assignment
>>> word[2:] = 'py'
TypeError: 'str' object does not support item assignment
```

要生成不同的字符串，应新建一个字符串：

```pycon
>>> 'J' + word[1:]
'Jython'
>>> word[:2] + 'py'
'Pypy'
```

内置函数 [`len()`](python-11-builtins.zh_CN.md#api-len) 返回字符串的长度：

```pycon
>>> s = 'supercalifragilisticexpialidocious'
>>> len(s)
34
```

<a id="section-3"></a>

## 3.3. 列表

Python 支持多种复合数据类型，可将不同值组合在一起。最常用的列表是用方括号标注，逗号分隔的一组值。列表可以包含不同类型的元素，但一般情况下，各个元素的类型相同：

```pycon
>>> squares = [1, 4, 9, 16, 25]
>>> squares
[1, 4, 9, 16, 25]
```

和字符串（及其他内置序列类型）一样，列表也支持索引和切片：

```pycon
>>> squares[0]
1
>>> squares[-1]
25
>>> squares[-3:]
[9, 16, 25]
```

列表还支持合并操作：

```pycon
>>> squares + [36, 49, 64, 81, 100]
[1, 4, 9, 16, 25, 36, 49, 64, 81, 100]
```

与不可变字符串不同, 列表是可变类型，其内容可以改变：

```pycon
>>> cubes = [1, 8, 27, 65, 125]
>>> 4 ** 3
64
>>> cubes[3] = 64
>>> cubes
[1, 8, 27, 64, 125]
```

你也可以通过使用 [`list.append()`](python-12-methods.zh_CN.md#api-list.append) *方法*，在列表末尾添加新条目（我们将在后文看到有关方法的更多介绍）:

```pycon
>>> cubes.append(216)
>>> cubes.append(7 ** 3)
>>> cubes
[1, 8, 27, 64, 125, 216, 343]
```

Python 中的简单赋值绝不会复制数据。 当你将一个列表赋值给一个变量时，该变量将引用现有的列表。你通过一个变量对列表所做的任何更改都会被引用它的所有其他变量看到。

```pycon
>>> rgb = ["Red", "Green", "Blue"]
>>> rgba = rgb
>>> id(rgb) == id(rgba)
True
>>> rgba.append("Alph")
>>> rgb
['Red', 'Green', 'Blue', 'Alph']
```

切片操作返回包含请求元素的新列表。以下切片操作会返回列表的浅拷贝：

```pycon
>>> correct_rgba = rgba[:]
>>> correct_rgba[-1] = "Alpha"
>>> correct_rgba
['Red', 'Green', 'Blue', 'Alpha']
>>> rgba
['Red', 'Green', 'Blue', 'Alph']
```

为切片赋值可以改变列表大小，甚至清空整个列表：

```pycon
>>> letters = ['a', 'b', 'c', 'd', 'e', 'f', 'g']
>>> letters
['a', 'b', 'c', 'd', 'e', 'f', 'g']
>>> letters[2:5] = ['C', 'D', 'E']
>>> letters
['a', 'b', 'C', 'D', 'E', 'f', 'g']
>>> letters[2:5] = []
>>> letters
['a', 'b', 'f', 'g']
>>> letters[:] = []
>>> letters
[]
```

内置函数 [`len()`](python-11-builtins.zh_CN.md#api-len) 也支持列表：

```pycon
>>> letters = ['a', 'b', 'c', 'd']
>>> len(letters)
4
```

还可以嵌套列表（创建包含其他列表的列表），例如：

```pycon
>>> a = ['a', 'b', 'c']
>>> n = [1, 2, 3]
>>> x = [a, n]
>>> x
[['a', 'b', 'c'], [1, 2, 3]]
>>> x[0]
['a', 'b', 'c']
>>> x[0][1]
'b'
```

<a id="section-4"></a>

## 3.4. 走向编程的第一步

当然，我们还能用 Python 完成比二加二更复杂的任务。 例如，我们可以像下面这样写出斐波那契数列初始部分的子序列：

```python
a, b = 0, 1
while a < 10:
    print(a)
    a, b = b, a+b
```

```text
0
1
1
2
3
5
8
```

本例引入了几个新功能。

第一行中的多重赋值：变量 `a` 和 `b` 同时获得新值 0 和 1。最后一行再次使用多重赋值。先从左到右求出等号右边所有表达式的值，再给各个变量赋新值。

[`while`](python-07-flow.zh_CN.md#section-2) 循环只要条件 (这里是 `a < 10`) 为真就会一直执行。 Python 和 C 一样，任何非零整数都为真，零为假。 这个条件也可以是字符串或列表类型的值，事实上，任何序列都可以：长度非零就为真，空序列则为假。 示例中的判断只是最简单的比较。比较运算符的写法和 C 语言一样: `<` (小于)、 `>` (大于)、 `==` (等于)、 `<=` (小于等于)、 `>=` (大于等于) 及 `!=` (不等于)。

循环体是缩进的。缩进是 Python 组织语句的方式。注意，同一块语句的每一行的缩进相同。

[`print()`](python-11-builtins.zh_CN.md#api-print) 函数输出给定参数的值。 除了可以以单一的表达式作为参数（比如，前面的计算器的例子），它还能处理多个参数，包括浮点数与字符串。 它输出的字符串不带引号，且各参数项之间会插入一个空格，这样可以实现更好的格式化操作，就像这样：

```pycon
>>> i = 256*256
>>> print('The value of i is', i)
The value of i is 65536
```

关键字参数 *end* 可以取消输出后的换行，或指定另一个结尾字符串：

```python
a, b = 0, 1
while a < 1000:
    print(a, end=',')
    a, b = b, a+b
```

```text
0,1,1,2,3,5,8,13,21,34,55,89,144,233,377,610,987,
```

**注释**

[^1]: 由于 `**` 比一元 `-` 的优先级高，`-3**2` 等价于 `-(3**2)`，结果是 `-9`。要得到 `9`，可以写成 `(-3)**2`。

[^2]: 特殊字符如 `\n` 在单引号和双引号里的意义相同。用单引号包围字符串时，双引号无需转义，而单引号要写成 `\'`。用双引号时则相反。
