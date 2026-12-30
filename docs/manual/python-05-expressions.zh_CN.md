# 6. 表达式

本章将解释 Python 中组成表达式的各种元素的含义。

<a id="section-1"></a>

## 6.1. 原子与显示式

原子是最基本的表达式元素。最简单的原子有[内置常量](python-12-constants.zh_CN.md), [名称](python-02-lexical.zh_CN.md#section-2)和[字面值](python-02-lexical.zh_CN.md#section-3)。更复杂的原子会以成对的分隔符标明：

- `()` (圆括号): 分组, 元组表示形式, yield 原子和生成器表达式；

- `[]` (方括号): 列表表示形式；

- `{}` (花括号): 字典和集合表示形式。

```text
atom    ::= identifier | literal | "(" [expression_list] ")"
          | list_display | dict_display | set_display
list_display ::= "[" [expression_list | comprehension] "]"
comprehension ::= expression "for" target "in" iterable [comp_iter]
comp_iter ::= "for" target "in" iterable [comp_iter] | "if" expression [comp_iter]
```

**名称**

当名称被绑定到一个对象时，对该原子求值将返回相应对象。当名称未被绑定时，尝试对其求值将引发 [`NameError`](python-12-types-exceptions.zh_CN.md#api-NameError) 异常。

**带圆括号的分组**

*带圆括号的分组*是用圆括号括起来的表达式。分组将被求值为与里面的表达式相同的值。

分组被用于覆盖或明确运算符优先级，采用与数学标记法相同的方式。例如：

```pycon
>>> 3 << 2 | 4
12
>>> 3 << (2 | 4)   # 覆盖 | (按位 OR) 的优先级
192
>>> (3 << 2) | 4   # 相当于没有圆括号（但更清楚）
12
```

请注意，括号内的内容并不都是组。具体而言，括号内的组必须恰好包含一个表达式，且不能以逗号结尾。

**容器显示式**

在构建内置容器（列表、集合、元组或字典）时，Python 提供了名为显示式的特殊语法。四种表示方式之间存在细微差异，具体将在以下章节中详细说明。不过，所有表示方式都由以逗号分隔、并置于成对分隔符之间的项组成。

例如，列表显示是一系列置于方括号内的表达式：

```pycon
>>> ["one", "two", "three"]
['one', 'two', 'three']
>>> [1 + 2, 2 + 3]
[3, 5]
```

空集没有特殊的语法。`{}` 字面量是一个字典显示式，用于构建一个空字典。不带任何参数调用 [`set()`](python-11-builtins.zh_CN.md#api-set)，即可获得一个空集。

```python
print((3), (3,))
pairs = [(x, y) for x in range(3) for y in range(x)]
print(pairs)  # [(1, 0), (2, 0), (2, 1)]
```

集合显示式和字典显示式都用花括号界定。空花括号始终创建空字典。

```text
set_display  ::= "{" (expression_list | comprehension) "}"
dict_display ::= "{" [pairs | dict_comp] "}"
pairs        ::= pair ("," pair)* [","]
pair         ::= expression ":" expression
dict_comp    ::= pair comp_for
```

字典显示式中，每一项用冒号分隔键和值。定位到同一个键的多项依次写入，保留最后一个值。集合显示式只保留互不相等的元素。列表保留所有项及其顺序。

```python
values = [2, 3, 2]
print([n*n for n in values])       # [4, 9, 4]
print(sorted({n*n for n in values}))  # [4, 9]
last = {values[i]: i for i in range(len(values))}
print(last[2], last[3])            # 2 1
```

容器显示式中的 `[*seq]` 和 `{**d}` 不可用。用 `list(seq)` 或 `dict(d)` 创建浅副本。要合并多个字典，可在第一个字典的副本上依次调用 [update](python-12-methods.zh_CN.md#api-dict.update)。

<a id="section-2"></a>

## 6.2. 初级表达式

```text
primary      ::= atom | attributeref | subscription | slicing | call
attributeref ::= primary "." identifier
subscription ::= primary "[" expression_list "]"
slicing      ::= primary "[" [lower] ":" [upper] [":" [step]] "]"
call         ::= primary "(" [arguments] ")"
```

**属性引用**

属性引用是后面带有一个句点加一个名称的初级表达式：

```text
attributeref ::= primary "." identifier
```

此初级表达式必须求值为一个支持属性引用的类型的对象，多数对象都支持此特性。随后该对象会被要求产生以指定标识符为名称的属性。所产生对象的类型和值会根据该对象来确定。对同一属性引用的多次求值可能产生不同的对象。

初级表达式可以连续出现。求值 `a[i].f(x)` 时先得到 `a[i]`，然后获取属性 `f`，最后以 `x` 的值为实参调用它。序列下标从零开始，负下标从末尾计数。切片不含终止位置。省略步长时默认取 1。零步长引发 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。

**实现说明**　列表支持负步长和跨项切片。字符串、字节串和元组使用非单位步长时会引发 [`NotImplementedError`](python-12-types-exceptions.zh_CN.md#api-NotImplementedError)。例如，`"abcd"[::-1]` 会失败。下例先构造列表，再对列表进行逆序切片。

```python
a = "abcd"
print(a[1:3], a[-1])  # bc d
letters = list(a)
print("".join(letters[::-1]))  # dcba
```

步长为正时，省略边界表示从开头取到末尾。步长为负时，默认从末项开始，向前取到首项之前的位置。显式给出的负下标先按序列长度换算。因此列表逆序切片时，省略终点与写出终点 `-1` 的含义不同。

```python
s = [10, 20, 30, 40]
print(s[3::-1])    # [40, 30, 20, 10]
print(s[3:-1:-1])  # []
print(s[-8:9:2])   # [10, 30]
```

<a id="section-3"></a>

## 6.3. 算术与移位

**幂运算符**

幂运算符的绑定比在其左侧的一元运算符更紧密；但绑定紧密程度不及在其右侧的一元运算符。

因此，在一个未加圆括号的幂运算符和单目运算符序列中，运算符将从右向左求值（这不会限制操作数的求值顺序）: `-1**2` 结果将为 `-1`。

当以两个参数调用时，幂运算符的语义与内置函数 [`pow()`](python-11-builtins.zh_CN.md#api-pow) 相同：它返回左参数以右参数为指数进行幂运算后的结果。数值型参数首先被[转换为共同的类型](python-12-methods.zh_CN.md#section-11)，结果也为此类型。

对于 int 类型的操作数，结果将具有与操作数相同的类型，除非第二个参数为负数；在那种情况下，所有参数会被转换为 float 类型并输出 float 类型的结果。例如，`10**2` 返回 `100`，而 `10**-2` 返回 `0.01`。

**一元算术和位运算**

所有一元算术和位运算具有相同的优先级：

```text
u_expr ::= power | "-" u_expr | "+" u_expr | "~" u_expr
```

单目运算符 `-` (负值) 将输出对数字参数的负值。

单目运算符 `+` (正值) 将不加修改地输出其数字参数。

单目运算符 `~` (取反) 将输出对其整数参数按位取反的结果。对 `x` 按位取反被定义为 `-(x+1)`。

在所有三种情况下，如果参数的类型不正确，将引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 异常。

**二元算术运算符**

`*` （乘法）运算符会返回其参数的乘积。参数必须同时为数字，或者其中一个参数为整数而另一个为序列。在前一种情况下，两个数字通过转换为共同的类型后再相乘；在后一种情况下，则执行序列重复操作；若重复因子为负数，则生成空序列。

`/` （除法）和 `//` （向下取整除法）运算符会返回其参数的商。数值参数首先经过[转换为共同的类型](python-12-methods.zh_CN.md#section-11)处理；整数除法的结果为浮点数，而整数向下取整除法的结果为整数；该结果相当于对数学除法结果应用“向下取整”函数后所得的值。除以零会触发 [`ZeroDivisionError`](python-12-types-exceptions.zh_CN.md#api-ZeroDivisionError) 异常。

`%` （取模）运算符用于计算第一个参数除以第二个参数后的余数。数值参数首先需满足转换为共同的类型条件。若右侧参数为零，则会触发 `ZeroDivisionError` 异常。这些参数可以是浮点数，例如 `3.14%0.7` 约等于 `0.34` （因为 `3.14` 等于 `4*0.7 + 0.34`）。取模运算符始终返回一个符号与第二个操作数相同的结果（或零）；结果的绝对值严格小于第二个操作数的绝对值。

整除与模运算符的联系可通过以下等式说明: `x == (x//y)*y + (x%y)`。此外整除与模也可通过内置函数 [`divmod()`](python-11-builtins.zh_CN.md#api-divmod) 来同时进行: `divmod(x, y) == (x//y, x%y)`。

整除运算符，模运算符和 [`divmod()`](python-11-builtins.zh_CN.md#api-divmod) 函数未被定义用于复数。如果有必要可以使用 [`abs()`](python-11-builtins.zh_CN.md#api-abs) 函数将其转换为浮点数。

`+` （加法）运算符会返回其所有参数的总和。这些参数必须要么均为数字，要么均为同类型的序列。在前一种情况下，数字转换为共同的类型，随后将它们相加；在后一种情况下，则将这些序列拼接在一起。

`-` （减法）运算符会计算其参数的差值。数值参数首先被转换为共同的类型。

除数 `y` 为正时，整数余数满足 `0 <= r < y`，除数为负时满足 `y < r <= 0`。因此 `divmod(7, -3)` 得到 `(-3, -2)`。浮点运算 [math.fmod](python-13-math.zh_CN.md#api-math.fmod) 使用另一种符号规则。

<a id="section-4"></a>

## 6.4. 比较与布尔运算

与 C 不同，Python 中所有比较运算的优先级相同，低于任何算术、移位或位运算。另一个与 C 不同之处在于 `a < b < c` 这样的表达式会按传统算术法则来解读：

```text
comparison ::=    or_expr (comp_operator or_expr)*
comp_operator ::= "<" | ">" | "==" | ">=" | "<=" | "!="
               | "is" ["not"] | ["not"] "in"
```

比较运算会产生布尔值: `True` 或 `False`。自定义的*富比较方法*可能返回非布尔值。在此情况下 Python 将在布尔运算上下文中对该值调用 [`bool()`](python-11-builtins.zh_CN.md#api-bool)。

比较运算可以任意串连，例如 `x < y <= z` 等价于 `x < y and y <= z`，除了 `y` 只被求值一次（但在两种写法下当 `x < y` 值为假时 `z` 都不会被求值）。

正式的说法是这样：如果 *`a`*, *`b`*, *`c`*, ..., *`y`*, *`z`* 为表达式而 *`op1`*, *`op2`*, ..., *`opN`* 为比较运算符，则 `a op1 b op2 c ... y opN z` 就等价于 `a op1 b and b op2 c and ... y opN z`，不同点在于每个表达式最多只被求值一次。

请注意 `a op1 b op2 c` 不意味着在 *`a`* 和 *`c`* 之间进行任何比较，因此，如 `x < y > z` 这样的写法是完全合法的（虽然也许不太好看）。

**成员检测运算**

运算符 `in` 和 `not in` 用于成员检测。如果 `x` 是 `s` 的成员则 `x in s` 求值为 [`True`](python-12-constants.zh_CN.md#api-True)，否则为 [`False`](python-12-constants.zh_CN.md#api-False)。 `x not in s` 返回 `x in s` 取反后的值。所有内置序列和集合类型以及字典都支持此运算，对于字典来说 `in` 检测其是否有给定的键。对列表和元组，表达式 `x in y` 等价于 `any(x is e or x == e for e in y)`。字典和集合通过哈希值查找元素，参与查找的键必须可哈希。例如，`[] in {1: 1}` 会引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)。

对于字符串类型来说，当且仅当 `x` 是 `y` 的子串时 `x in y` 为 `True`。空字符串总是被视为任何其他字符串的子串，因此 `"" in "abc"` 将返回 `True`。

**标识号比较**

运算符 `is` 和 `is not` 用于检测对象的标识号：当且仅当 `x` 和 `y` 是同一对象时 `x is y` 为真。一个对象的标识号可使用 [`id()`](python-11-builtins.zh_CN.md#api-id) 函数来确定。 `x is not y` 会产生相反的逻辑值。

**布尔运算**

```text
or_test ::=  and_test | or_test "or" and_test
and_test ::= not_test | and_test "and" not_test
not_test ::= comparison | "not" not_test
```

在执行布尔运算的情况下，或是当表达式被用于流程控制语句时，以下值会被解读为假值: `False`, [`None`](python-12-constants.zh_CN.md#api-None), 所有类型的数字零，以及空字符串和空容器（包括字符串、元组、列表、字典、集合）。所有其他值都会被解读为真值。用户自定义对象可通过提供 `__bool__()` 方法来定制其逻辑值。

运算符 `not` 将在其参数为假值时产生 `True`，否则产生 `False`。

表达式 `x and y` 首先对 *`x`* 求值；如果 *`x`* 为假则返回该值；否则对 *`y`* 求值并返回其结果值。

表达式 `x or y` 首先对 *`x`* 求值；如果 *`x`* 为真则返回该值；否则对 *`y`* 求值并返回其结果值。

请注意 `and` 和 `or` 都不限制其返回的值和类型必须为 `False` 和 `True`，而是返回最后被求值的操作数。此行为是有必要的，例如假设 `s` 为一个当其为空时应被替换为某个默认值的字符串，表达式 `s or 'foo'` 将产生希望的值。由于 `not` 必须创建一个新值，不论其参数为何种类型它都会返回一个布尔值（例如，`not 'foo'` 结果为 `False` 而非 `''`。）

```python
print(-7 // 3, -7 % 3)  # -3 2
values = []
print(values and values[0])  # []
print(10 if not values else values[0])  # 10
```

`x or default` 会替换所有假值，包括空串、零和空列表。若只需替换缺失的结果，写成 `default if x is None else x`。连续比较相当于用 `and` 连接两次判断，并把中间操作数的值保存下来。若求中间操作数的值会读取输入或推进迭代器，这一区别就会影响结果。

```python
it = iter([5, 8])
print(0 < next(it) < 10)  # True
print(next(it))           # 8
```

**相等性、顺序与同一性**　数值按值比较，所以 `1 == 1.0` 为真。列表和元组是两种不同类型的序列，即使各项相同，`[1] == (1,)` 仍为假。用 `<` 比较这两个对象会引发 `TypeError`。同类列表按字典序比较，第一对不相等的项决定顺序。若一方是另一方的前缀，较短的一方在前。

集合的 `<` 表示真子集。两个不同的集合可以互不包含，此时 `a < b`、`a == b` 和 `a > b` 同时为假。若要按元素个数排序，使用 `sorted(groups, key=len)`。

**条件表达式**

条件表达式（有时称为“三元运算符”）是 if-else 语句的替代物。由于它是表达式，它会返回一个值并可作为子表达式出现。

表达式 `x if C else y` 首先是对条件 *`C`* 而非 *`x`* 求值。如果 *`C`* 为真，*`x`* 将被求值并返回其值；否则将对 *`y`* 求值并返回其值。

```pycon
>>> n = 2
>>> print('positive' if n > 0
...       else 'negative' if n < 0
...       else 'zero')
positive
```

<a id="section-5"></a>

## 6.5. 常用运算符，优先级从高到低

下表对 Python 中运算符的优先顺序进行了总结，从最高优先级（最先绑定）到最低优先级（最后绑定）。相同单元格内的运算符具有相同优先级。除非语法显式地指明，否则运算符均为双目运算符。相同单元格内的运算符从左至右组合的（只有幂运算符和条件表达式是从右至左组合的）。

| 写法 | 含义 |
| --- | --- |
| `f(x)`　`a[i]`　`a.x` | 调用、下标、属性 |
| `**` | 乘幂，向右结合 |
| `+x`　`-x`　`~x` | 正、负、按位取反 |
| `*`　`/`　`//`　`%` | 乘、除、向下取整除、余数 |
| `+`　`-` | 加和减 |
| `<<`　`>>` | 左移、右移 |
| 位运算 | 按位与、异或、或，优先级依次降低 |
| `<`　`<=`　`==`　`!=`　`>`　`>=` | 比较，和 in、not in、is、is not 同级 |
| `not`　`and`　`or` | 逻辑运算，优先级依次降低 |
| `x if test else y` | 只计算被选中的分支 |

按位与、异或、或分别写作 `&`、`^`、`|`。

[`lambda`](python-08-functions.zh_CN.md#section-4) 表达式的优先级低于条件表达式。`lambda x: x if x > 0 else 0` 返回一个函数，判断发生在调用时。若要在两个函数中立即选择一个，可以写成 `f if enabled else g`。

<a id="section-6"></a>

## 6.6. 求值顺序

Python 按从左至右的顺序对表达式求值。但注意在对赋值操作求值时，右侧会先于左侧被求值。

在以下几行中，表达式按后缀数字的顺序求值：

```text
expr1, expr2, expr3, expr4
(expr1, expr2, expr3, expr4)
expr1 + expr2 * (expr3 - expr4)
expr1(expr2, expr3, *expr4, **expr5)
expr3, expr4 = expr1, expr2
```

结合次序决定操作数的分组。幂运算符与其左侧操作数的结合比左侧的一元运算符紧密，与其右侧操作数的结合则不及右侧的一元运算符。`-2**2` 按 `-(2**2)` 求值，结果为 `-4`。`2**-2` 按 `2**(-2)` 求值，结果为 `0.25`。

调用表达式先求被调用对象，再求各实参。例如，`f(g(), h())` 先查找 `f`，再调用 `g` 和 `h`，最后调用 `f`。赋值语句在写入目标之前求右侧表达式的值。参见[赋值目标](python-06-statements.zh_CN.md#section-1)。

下列三个调用按位置从左到右执行。只有当三个操作数都已产生，才开始执行内层乘幂。因而求值次序与右结合规则可同时成立。

```python
seen = []
def term(x):
    seen.append(x)
    return x

answer = term(2) ** term(3) ** term(1)
print(seen)    # [2, 3, 1]
print(answer)  # 8
```

**字典显示式**　各项按书写顺序求值。对单个 `key: value` 项，计算器的解释器先计算值，再计算键。当两个表达式从同一个迭代器中取值时，求值顺序会改变键值的对应关系。

```python
items = iter([1, 2, 3, 4])
d = {next(items): next(items), next(items): next(items)}
print(d[2], d[4])  # 1 3
```

需要按键、值的次序读取时，先写 `key = next(items)` 和 `value = next(items)`，再写 `d[key] = value`。这也明确了只有键而缺少最后一个值时，在哪一步会引发 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration)。

<a id="section-7"></a>

## 6.7. 推导式和生成器表达式

在最简单的形式中，一个推导式由单个表达式及紧随其后的 `for` 子句组成。`for` 子句的语法与 [for statement](python-07-flow.zh_CN.md#section-2) 的 header 相同，但不含末尾的冒号。

例如，前十个非负整数的平方组成的列表为：

```pycon
>>> [x**2 for x in range(10)]
[0, 1, 4, 9, 16, 25, 36, 49, 64, 81]
```

在运行时，列表推导会创建一个新列表。`in` 之后的表达式必须求值为一个可迭代对象。对于该可迭代对象的每个元素，该元素会被绑定到 `for` 子句的目标上，其方式类似于 `for` 语句；随后，`for` 之前的表达式会在当前作用域中结合该目标进行求值，并将结果添加到新列表中。因此，上述示例大致等价于定义并调用以下函数：

```text
def make_list_of_squares(iterable):
    result = []
    for x in iterable:
        result.append(x**2)
    return result

make_list_of_squares(range(10))
```

**生成器表达式**

生成器表达式的语法与列表推导式相同，不同之处在于前者被置于括号内，而非方括号内。例如：

```pycon
>>> iterator = (x ** 2 for x in range(10))
```

在运行时，生成器表达式会求值为一个生成器迭代器，其产生的值与相应的列表推导式相同：

```pycon
>>> list(iterator)
[0, 1, 4, 9, 16, 25, 36, 49, 64, 81]
```

```python
pairs = [(x, y) for x in [1, 2] for y in [2, 3] if x < y]
print(pairs)  # [(1, 2), (1, 3), (2, 3)]
squares = (x * x for x in range(4))
print(sum(squares), list(squares))  # 14 []
```

[`sum`](python-11-builtins.zh_CN.md#api-sum) 消耗整个迭代器。需要再遍历时，重新构造生成器表达式，或在结果数量允许时保存列表。

紧接第一个 `for` 的可迭代表达式只求值一次。其后的每个 `for` 则在先前各层选定了变量值之后求一个新的可迭代对象。因此内层区间的边界可以引用外层变量。把筛选条件从内层挪到外层，还可能减少计算内层区间的次数。

```python
n = 4
pairs = [(i, j) for i in range(n)
         if i % 2 == 0
         for j in range(i)]
print(pairs)  # [(2, 0), (2, 1)]
```

当 `i` 为 0 时通过了筛选，但 `range(0)` 为空，没有一项被加入。`i` 为 1 或 3 时连内层的 [`range`](python-11-builtins.zh_CN.md#api-range) 也不会求值。若把 [`if`](python-07-flow.zh_CN.md#section-1) 放在最后，结果相同，筛选条件却要对每一对 `(i, j)` 求值。

<a id="section-8"></a>

## 6.8. 位运算

**移位运算**

移位运算的优先级低于算术运算：

```text
shift_expr ::= a_expr | shift_expr ("<<" | ">>") a_expr
```

这些运算符接受整数参数。它们会将第一个参数左移或右移第二个参数所指定的比特位数。

右移 *`n`* 位被定义为被 `pow(2,n)` 整除。左移 *`n`* 位被定义为乘以 `pow(2,n)`。

**二元位运算**

三种位运算具有各不相同的优先级：

```text
and_expr ::= shift_expr | and_expr "&" shift_expr
xor_expr ::= and_expr | xor_expr "^" and_expr
or_expr ::=  xor_expr | or_expr "|" xor_expr
```

两个整数的 `&`、`^`、`|` 分别计算按位与、按位异或、按位或。两个集合使用相同的符号，分别表示交集、对称差集和并集，见[集合类型](python-12-methods.zh_CN.md#section-5)。

对整数，`x & mask` 提取掩码中为 1 的位，`x | mask` 把对应位置 1，`x ^ mask` 翻转这些位。按位取反满足 `~x == -x - 1`。若只需要最低八位，取反后还应与 `0xff` 相与。

负移位计数引发 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。

从第 `k` 位开始、宽度为 `w` 的字段可用 `(value >> k) & ((1 << w) - 1)` 读出。写入前先清空该字段，避免遗留原值中的置位。下面替换一个字节中的第 2 至 4 位，最低位编号为 0。

```python
value = 0xff
mask = 7 << 2
value = (value & ~mask) | (2 << 2)
print(hex(value))         # 0xeb
print((value >> 2) & 7)   # 2
```

<a id="section-9"></a>

## 6.9. 表达式列表

```text
expression_list ::= expression ("," expression)* [","]
```

除了作为列表或集合显示的一部分，包含至少一个逗号的表达式列表将生成一个元组。元组的长度就是列表中表达式的数量。表达式将从左至右被求值。

末尾的逗号仅在创建单条目元组，比如 `1,` 时才是必需的；在所有其他情况下它都是可选项。没有末尾逗号的单独表达式不会创建一个元组，而是产生该表达式的值。 （要创建一个空元组，应使用一对内容为空的圆括号: `()`。）

调用中的逗号通常分隔实参。`f(1, 2)` 传入两个整数，`f((1, 2))` 传入一个二元组，`f((1,))` 传入一个单项元组。`f(1,)` 中的逗号结束实参列表，传入的仍是整数。

下标中的逗号把多个表达式组成一个键。一个以整数对为键的字典可用这种写法表示稀疏表。列表要求整数或切片下标，二维列表则需要连续两次下标操作。

```python
cells = {(0, 1): 7, (2, 3): 5}
print(cells[0, 1])          # 7
print(cells.get((1, 0), 0))  # 0
rows = [[3, 7], [4, 5]]
print(rows[0][1])           # 7
```

只有一个实参的调用和只有一个元素的元组尤其容易混淆。`return value,` 会把 `value` 包成元组。调用者若写 `item, = f()`，就对返回值做一次解包，要求恰有一项。少写等号前的逗号，`item` 所指的就是整个返回值。
