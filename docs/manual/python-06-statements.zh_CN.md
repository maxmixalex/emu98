# 7. 简单语句

简单语句占一个逻辑行。分号可以分隔同一逻辑行中的多条简单语句。表达式语句执行求值，脚本不会自动显示求值结果。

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

先求右侧的值，再按从左到右的顺序写入目标。名称绑定对象，属性赋值和下标赋值请求现有对象修改自身。赋值语句不产生可供外层表达式使用的值。

```python
items = [10, 20]
i = 0
i, items[i] = 1, items[0] + 3
print(items)  # [10, 13]
```

先得到 1 和 13。写入 i 后再计算第二个目标的下标，因此改写的是 items[1]。解包时若元素个数与目标不符，会引发 ValueError。

**切片赋值**　对列表的连续区域赋值时，替换序列的长度可以与原区域不同。赋给空切片可插入元素，赋入空列表可删除区域。原列表对象保持不变，所有别名都能看到新的长度。

```python
a = [10, 40]
b = a
a[1:1] = (20, 30)
print(b)  # [10, 20, 30, 40]
a[1:3] = []
print(b)  # [10, 40]
```

在 OS 3.50 上，列表和元组可直接作为连续切片赋值的右侧。若右侧是生成器，先用 `list` 收集各项。直接传入生成器会引发 `TypeError`。读取 `a[::2]` 可以成功，给同一切片赋值或执行 `del a[::2]` 则引发 `NotImplementedError`。

<a id="section-2"></a>

## 7.2. 增强赋值

`target += expression` 只定位目标一次。列表可以原地扩展，别名也能看到结果。整数相加会产生一个新整数。`-=`、`*=`、`//=` 等使用对应的运算。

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

`TypeError` 不会撤销已经追加的元素。若本意就是扩充这个列表，用 `row[0].extend([2])` 即可。若要产生新的元组并保留原来的列表，可用 `new = (row[0] + [2],)`。

<a id="section-3"></a>

## 7.3. del

`del name` 移除绑定。`del seq[i]` 删除一个可变序列元素，后面的元素左移。`del mapping[key]` 删除键值对，缺键时引发 KeyError。删除某个名称之后，其他名称仍可引用同一对象。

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

`pass` 无操作。语法要求语句块时可用它占位。循环中的 pass 会继续执行本轮剩余语句，`continue` 才会跳到下一轮。

```text
pass_stmt ::= "pass"
```

仅含注释或空行的缩进区域不构成语句组。占位的函数体中可写 `pass`，调用时仍会按正常规则返回 `None`。若函数不应被调用，可以显式引发 `NotImplementedError`。

<a id="section-5"></a>

## 7.5. assert 语句

`assert test, message` 先求值测试表达式。结果为假时才求值消息表达式，并以该值引发 `AssertionError`。消息可省略。

断言用于说明前面一段计算应当建立的条件。拒绝不合格读数属于正常输入处理，应用条件分支或显式引发 `ValueError`。把诊断表达式放在逗号后面，只有断言失败才会计算它。写成 `assert (test, message)` 会测试一个非空元组，即使 `test` 为假也会通过。

<a id="section-6"></a>

## 7.6. return 与 yield 语句

`return` 结束当前函数调用并把结果传给调用方。省略表达式时返回 `None`。`yield` 将值交给生成器的调用方，同时挂起执行帧。二者的差异见[生成器](python-08-functions.zh_CN.md)。

```text
return_stmt ::= "return" [expression_list]
yield_stmt  ::= yield_expression
yield_expression ::= "yield" [expression_list | "from" expression]
```

`return` 必须在函数体中。若有尚未退出的 `finally` 子句，先保存返回表达式的值，待清理结束才把它交给调用方。`yield` 可以作为表达式出现。`v = yield x` 先把 `x` 交给调用者，恢复执行后才绑定 `v`。其值由 [send](python-12-methods.zh_CN.md#api-generator.send) 提供。

`return` 的表达式在离开函数前求值。若执行路径经过 `finally`，待返回的对象会一直保留到清理完成。在 `finally` 中给存放结果的名称赋新值，并不会更换已经选定的对象。在 `finally` 中修改该对象，调用者则能看到修改。详见[清理和控制流](python-09-errors.zh_CN.md#section-5)。

<a id="section-7"></a>

## 7.7. break 与 continue 语句

`break` 终止最近的外围循环。`continue` 开始其下一次迭代。这两条语句都不能跨越函数或类定义去控制外层的循环。循环的 `else` 子句见[复合语句](python-07-flow.zh_CN.md)。

<a id="section-8"></a>

## 7.8. 其他简单语句

```text
raise_stmt    ::= "raise" [expression ["from" expression]]
global_stmt   ::= "global" identifier ("," identifier)*
nonlocal_stmt ::= "nonlocal" identifier ("," identifier)*
```

`raise` 指定异常类或实例。处理异常过程中省略实参时，重新引发当前异常。传播顺序和处理器的匹配见[异常](python-09-errors.zh_CN.md)。

`global` 和 `nonlocal` 是对整个代码块生效的声明。前者使赋值写入定义该函数的模块，后者使赋值写入最近的外围函数已有的绑定。若不存在这样的外围函数绑定，`nonlocal` 会在编译时引发 `SyntaxError`。参见[名称解析](python-04-scope.zh_CN.md#section-3)。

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

在 SHELL 中，解释器显示非 `None` 的表达式结果。`print("A")` 写出字符后返回 `None`，所以屏幕没有额外的结果行。文件和交互命令的区别见[交互式输入](python-toplevel.zh_CN.md#section-3)。
