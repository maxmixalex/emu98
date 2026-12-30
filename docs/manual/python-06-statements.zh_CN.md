# 7. 简单语句

简单语句由一个单独的逻辑行构成。多条简单语句可以存在于同一行内并以分号分隔。简单语句的句法为：

```text
assignment ::= (targets "=")+ expression_list
augmented  ::= target augop expression
del_stmt   ::= "del" targets
assert_stmt ::= "assert" expression ["," expression]
return_stmt ::= "return" [expression_list]
```

<a id="section-1"></a>

## 7.1. 赋值目标

`target = expression`

赋值语句用于将名称（重）绑定到特定值，以及修改属性或可变对象的成员项：

赋值语句会对指定的表达式列表进行求值（注意这可能为单一表达式或是由逗号分隔的列表，后者将产生一个元组）并将单一结果对象从左至右逐个赋值给目标列表。

赋值是根据目标（列表）的形式递归定义的。当目标是可变对象的一部分（属性引用或抽取）时，该可变对象必须最终执行赋值并决定其是否有效，如果赋值操作不可接受则可能引发异常。各种类型所遵循的规则和所引发的异常在对象类型的定义中给出（参见[标准类型层次](python-03-collections.zh_CN.md#section-2)）。

对象赋值的目标对象可以包含于圆括号或方括号内，具体操作按以下方式递归地定义。

如果目标列表为后面不带逗号、可以包含于圆括号内的单一目标，则将对象赋值给该目标。

否则：

如果目标列表包含一个带有星号前缀的目标，这称为“加星”目标：则该对象至少必须为与目标列表项数减一相同项数的可迭代对象。该可迭代对象前面的项将按从左至右的顺序被赋值给加星目标之前的目标。该可迭代对象末尾的项将被赋值给加星目标之后的目标。然后该可迭代对象中剩余项的列表将被赋值给加星目标（该列表可以为空）。

否则：该对象必须为具有与目标列表相同项数的可迭代对象，这些项将按从左至右的顺序被赋值给对应的目标。

对象赋值给单个目标的操作按以下方式递归地定义。

如果目标为标识符（名称）:

如果该名称未出现于当前代码块的 [`global`](python-06-statements.zh_CN.md#section-8) 或 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 语句中：该名称将被绑定到当前局部命名空间的对象。

否则：该名称将被分别绑定到全局命名空间或由 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 所确定的外层命名空间的对象。

如果该名称已经被绑定则将被重新绑定。

如果目标为属性引用：引用中的原型表达式会被求值。它应该产生一个具有可赋值属性的对象；否则将引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)。该对象会被要求将被赋值对象赋值给指定的属性；如果它无法执行赋值，则会引发异常 (通常应为 [`AttributeError`](python-12-types-exceptions.zh_CN.md#api-AttributeError) 但并不强制要求)。

注意：如果该对象为类实例并且属性引用在赋值运算符的两侧都出现，则右侧表达式 `a.x` 可以访问实例属性或（如果实例属性不存在）类属性。左侧目标 `a.x` 将总是设定为实例属性，并在必要时创建该实例属性。因此 `a.x` 的两次出现不一定指向相同的属性：如果右侧表达式指向一个类属性，则左侧会创建一个新的实例属性作为赋值的目标：

```text
class Cls:
    x = 3             # 类变量
inst = Cls()
inst.x = inst.x + 1   # 将 inst.x 改为 4 而 Cls.x 仍为 3
```

如果原型为一个可变序列对象（例如列表），抽取应产生一个整数。如其为负值，则再加上序列长度。结果值必须为一个小于序列长度的非负整数，序列将把被赋值对象赋值给该整数指定索引号的项。如果索引超出范围，将会引发 [`IndexError`](python-12-types-exceptions.zh_CN.md#api-IndexError) (给被抽取序列赋值不能向列表添加新项)。

如果原型为一个映射对象（例如字典），下标必须具有与该映射的键类型相兼容的类型，然后映射中会创建一个将下标映射到被赋值对象的键/值对。这可以是替换一个现有键/值对并保持相同键值，也可以是插入一个新键/值对（如果具有相同值的键不存在）。

```python
items = [10, 20]
i = 0
i, items[i] = 1, items[0] + 3
print(items)  # [10, 13]
```

右侧的结果为 `(1, 13)`。赋值给 `i` 后，第二个目标的下标才求值，因此修改的是 `items[1]`。若不能按照目标列表的结构解包，项数不匹配时会引发 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。

**切片赋值**　对列表的连续区域赋值时，替换序列的长度可以与原区域不同。赋给空切片可插入元素，赋入空列表可删除区域。原列表对象保持不变，所有别名都能看到新的长度。

```python
a = [10, 40]
b = a
a[1:1] = (20, 30)
print(b)  # [10, 20, 30, 40]
a[1:3] = []
print(b)  # [10, 40]
```

连续切片接受列表和元组作为替换序列。生成器须先用 [`list`](python-11-builtins.zh_CN.md#api-list) 转换，直接赋值会引发 `TypeError`。可以读取 `a[::2]`，但向这个切片赋值或执行 `del a[::2]` 会引发 [`NotImplementedError`](python-12-types-exceptions.zh_CN.md#api-NotImplementedError)。

<a id="section-2"></a>

## 7.2. 增强赋值

增强赋值语句就是在单个语句中将二元运算和赋值语句合为一体：

增强赋值语句将对目标和表达式列表求值（与普通赋值语句不同的是，前者不能为拆包），对两个操作数相应类型的赋值执行指定的二元运算，并将结果赋值给原始目标。目标仅会被求值一次。

增强赋值语句如 `x += 1` 可以被改写为 `x = x + 1` 以获得类似的、但并非完全等价的效果。在增强赋值版本中，`x` 仅会被求值一次。而且，在可能的情况下，实际的运算是*原地*执行的，这意味着并不是创建一个新对象并将其赋值给目标，而是直接修改原对象。

不同于普通赋值，增强赋值会在对右手边求值*之前*对左手边求值。例如，`a[i] += f(x)` 首先查找 `a[i]`，然后对 `f(x)` 求值并执行加法操作，最后将结果写回到 `a[i]`。

除了在单个语句中赋值给元组和多个目标的例外情况，增强赋值语句的赋值操作处理方式与普通赋值相同。类似地，除了可能存在*原地*操作行为的例外情况，增强赋值语句执行的二元运算也与普通二元运算相同。

```python
a = [1]
b = a
a += [2]
print(b, a is b)  # [1, 2] True
a = a + [3]
print(b, a is b)  # [1, 2] False
```

第一次增量赋值扩展原列表。第二次加法创建新列表，再把 `a` 绑定到新列表。执行 `a[i] += f()` 时，先定位列表项并读取原值，再调用 `f`。普通赋值 `a[i] = f()` 则先调用函数，再定位列表项。如果 `f` 修改 `a` 或 `i`，两种顺序会产生不同的结果。

增强赋值包含读、运算和写回三个动作。即使运算就地完成，写回动作仍会发生。以下元组的第一项是列表。列表的原地加法成功，随后把结果写回元组的动作却因元组不可变而失败。

```python
row = ([1],)
try:
    row[0] += [2]
except TypeError:
    print(row[0])  # [1, 2]
```

[`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 不会撤销已经追加的元素。若本意就是扩充这个列表，用 `row[0].extend([2])` 即可。若要产生新的元组并保留原来的列表，可用 `new = (row[0] + [2],)`。

<a id="section-3"></a>

## 7.3. del

目标列表的删除将从左至右递归地删除每一个目标。

删除名称会从局部或全局命名空间中移除该名称的绑定，具体取决于该名称是否出现在同一代码块中的 [`global`](python-06-statements.zh_CN.md#section-8) 语句中。尝试删除未绑定的名称会引发 [`NameError`](python-12-types-exceptions.zh_CN.md#api-NameError) 异常。

属性引用和抽取的删除会被传递给相关的原型对象；切片的删除通常等价于赋值一个正确类型的空切片（但即使是这一点也是由被切片的对象决定的）。

`del seq[i]` 删除列表中的一项，后续元素左移。`del mapping[key]` 删除一个键值对，键不存在时引发 [`KeyError`](python-12-types-exceptions.zh_CN.md#api-KeyError)。

按多个已知下标删除元素时，按下标从大到小处理。删除较小的下标会改变其后各项的位置。例如，从四项列表中依次删除第 1 和第 3 号元素，第二次操作的下标已超出缩短后的列表范围。

```python
values = [4, 0, 8, 0]
for i in range(len(values) - 1, -1, -1):
    if values[i] == 0:
        del values[i]
print(values)  # [4, 8]
```

`del a[:]` 删除列表中的全部项，`del a` 撤销名称的绑定。若 `b` 也指向这个列表，前者使 `b` 变空，后者让 `b` 仍能取得原来的全部内容。在函数中，`del x` 对作用域判定的影响与给 `x` 赋值相同。若要删除模块全局绑定，须在该函数中声明 `global x`。

<a id="section-4"></a>

## 7.4. pass

```text
pass_stmt ::= "pass"
```

`pass` 是一个空操作。当它被执行时，什么都不发生。它适合当语法上需要一条语句但并不需要执行任何代码时用来临时占位，例如：

```text
def f(arg): pass    # 一个（目前）不做任何事的函数

class C: pass       # 一个（目前）没有任何方法的类
```

仅含注释或空行的缩进区域不构成语句组。占位的函数体中可写 `pass`，调用时仍会按正常规则返回 [`None`](python-12-constants.zh_CN.md#api-None)。若函数不应被调用，可以显式引发 [`NotImplementedError`](python-12-types-exceptions.zh_CN.md#api-NotImplementedError)。

<a id="section-5"></a>

## 7.5. assert 语句

assert 语句是在程序中插入调试性断言的简便方式：

```text
assert_stmt ::= "assert" expression ["," expression]
```

简单形式 `assert expression` 等价于

```text
if __debug__:
    if not expression: raise AssertionError
```

扩展形式 `assert expression1, expression2` 等价于

```text
if __debug__:
    if not expression1: raise AssertionError(expression2)
```

断言用于说明前面一段计算应当建立的条件。拒绝不合格读数属于正常输入处理，应用条件分支或显式引发 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。把诊断表达式放在逗号后面，只有断言失败才会计算它。写成 `assert (test, message)` 会测试一个非空元组，即使 `test` 为假也会通过。

<a id="section-6"></a>

## 7.6. return 与 yield 语句

`return` 在语法上只会出现于函数定义所嵌套的代码，不能直接出现在类的定义体中。

如果提供了表达式列表，它将被求值，否则以 `None` 替代。

`return` 会离开当前函数调用，并以表达式列表 (或 `None`) 作为返回值。

当 `return` 将控制流传出一个带有 [`finally`](python-09-errors.zh_CN.md#section-5) 子句的 [`try`](python-09-errors.zh_CN.md#section-2) 语句时，该 `finally` 子句会先被执行然后再真正离开该函数。

```text
return_stmt ::= "return" [expression_list]
yield_stmt  ::= yield_expression
yield_expression ::= "yield" [expression_list | "from" expression]
```

含有 `yield` 的函数称为[生成器函数](python-08-functions.zh_CN.md#section-6)。`yield` 可以作为表达式出现。`v = yield x` 先把 `x` 交给调用者，恢复执行后才绑定 `v`。其值由 [send](python-12-methods.zh_CN.md#api-generator.send) 提供。

`return` 的表达式在离开函数前求值。若执行路径经过 `finally`，待返回的对象会一直保留到清理完成。在 `finally` 中给存放结果的名称赋新值，并不会更换已经选定的对象。在 `finally` 中修改该对象，调用者则能看到修改。详见[清理和控制流](python-09-errors.zh_CN.md#section-5)。

<a id="section-7"></a>

## 7.7. break 与 continue 语句

```text
break_stmt ::= "break"
```

`break` 在语法上只会出现于 [`for`](python-07-flow.zh_CN.md#section-2) 或 [`while`](python-07-flow.zh_CN.md#section-2) 循环所嵌套的代码，但不会出现于该循环内部的函数或类定义所嵌套的代码。

它会终结最近的外层循环，如果循环有可选的 `else` 子句，也会跳过该子句。

如果一个 [`for`](python-07-flow.zh_CN.md#section-2) 循环被 `break` 所终结，该循环的控制目标会保持其当前值。

当 `break` 将控制流传出一个带有 [`finally`](python-09-errors.zh_CN.md#section-5) 子句的 [`try`](python-09-errors.zh_CN.md#section-2) 语句时，该 `finally` 子句会先被执行然后再真正离开该循环。

```text
continue_stmt ::= "continue"
```

`continue` 在语法上只会出现于 [`for`](python-07-flow.zh_CN.md#section-2) 或 [`while`](python-07-flow.zh_CN.md#section-2) 循环所嵌套的代码中，但不会出现于该循环内部的函数或类定义中。它会继续执行最近的外层循环的下一个轮次。

当 `continue` 将控制流传出一个带有 [`finally`](python-09-errors.zh_CN.md#section-5) 子句的 [`try`](python-09-errors.zh_CN.md#section-2) 语句时，该 `finally` 子句会先被执行然后再真正开始循环的下一个轮次。

循环的 `else` 子句见[复合语句](python-07-flow.zh_CN.md#section-3)。

<a id="section-8"></a>

## 7.8. 其他简单语句

```text
raise_stmt    ::= "raise" [expression ["from" expression]]
global_stmt   ::= "global" identifier ("," identifier)*
nonlocal_stmt ::= "nonlocal" identifier ("," identifier)*
```

[`raise`](python-09-errors.zh_CN.md#section-1) 指定异常类或实例。处理异常过程中省略实参时，重新引发当前异常。传播顺序和处理器的匹配见[异常](python-09-errors.zh_CN.md)。

**全局名称和非局部名称**

`global` 语句将使其所列出的标识符被解读为全局变量。在函数中给模块全局名称赋值，需要先声明 `global`。仅读取全局变量的值不需要这样的声明。

**程序员注意事项:** `global` 是对解析器的指令。它仅对与 `global` 语句同时被解析的代码起作用。特别地，包含在提供给内置 [`exec()`](python-11-builtins.zh_CN.md#api-exec) 函数字符串或代码对象中的 `global` 语句并不会影响包含该函数调用的代码块，而包含在这种字符串中的代码也不会受到包含该函数调用的代码中的 `global` 语句影响。这同样适用于 [`eval()`](python-11-builtins.zh_CN.md#api-eval) 函数。

当一个函数或类的定义嵌套（被包围）在其他函数的定义中时，其非局部作用域就是包围它的函数的局部作用域。 `nonlocal` 语句会使其所列出的标识符指向之前在非局部作用域中绑定的名称。它允许封装的代码重新绑定这样的非局部标识符。如果一个名称在多个非局部作用域中都被绑定，则会使用最近的绑定。如果一个名称在任何非局部作用域中都未被绑定，或者不存在非局部作用域，则会引发 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)。

参见[名称解析](python-04-scope.zh_CN.md#section-3)。

`import m as n` 将模块对象绑定到 `n`。`from m import v as n` 将属性 `m.v` 的当前值绑定到 `n`。如果多个导入项中有一项失败，先前已经完成的导入仍然有效。模块怎样查找和初始化，见[导入系统](python-10-modules.zh_CN.md)。

<a id="section-9"></a>

## 7.9. 多重赋值和解包

`a = b = []` 只创建一个列表。`a, b = [], []` 创建两个。解包时，目标数量应与右侧提供的值相同。有星号的目标则收集其余值，结果为一个列表。

```python
first, *middle, last = [3, 4, 5, 6]
print(first, middle, last)  # 3 [4, 5] 6
i = 0
a = [10, 20]
i, a[i] = 1, 30
print(a)  # [10, 30]
```

最后一次赋值先把 `i` 改为 1，再计算目标 `a[i]` 的下标。若两个目标互相影响，分成多行可以明确这一顺序。

只要元素个数符合要求，任何可迭代对象都可用于解包。嵌套目标逐层接收值。若后续目标赋值失败，已完成的赋值不会撤销。

```python
a = 0
row = [4]
try:
    a, row[1] = 3, 8
except IndexError:
    print(a, row)  # 3 [4]
```

这里解包本身成功。列表中没有第 1 号位置，所以写入 `row[1]` 失败。若共享数据只能接收完整有效的记录，先解包到局部名称，并检查所有目标下标。

<a id="section-10"></a>

## 7.10. 表达式语句

```text
expression_stmt ::= expression_list
```

表达式语句先完成求值。在文件中，结果随后被丢弃，函数调用产生的副作用保留。例如 `values.sort()` 修改列表，`sorted(values)` 构造新列表。若这两条调用都是独立的表达式语句，只有前者能改变 `values` 的内容。

在交互模式下，如果结果值不为 `None`，它会通过内置的 [`repr()`](python-11-builtins.zh_CN.md#api-repr) 函数转换为一个字符串，该结果字符串将以单独一行的形式写入标准输出（例外情况是如果结果为 `None`，则该过程调用不产生任何输出。）

在 SHELL 中，`print("A")` 写出字符后返回 [`None`](python-12-constants.zh_CN.md#api-None)，所以屏幕没有额外的结果行。文件和交互命令的区别见[交互式输入](python-toplevel.zh_CN.md#section-3)。
