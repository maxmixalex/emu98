# 8.7. 函数定义与调用

```text
funcdef     ::= "def" name "(" [parameters] ")" ["->" expression] ":" suite
parameter   ::= name [":" expression] ["=" expression]
call        ::= primary "(" [arguments] ")"
lambda_expr ::= "lambda" [parameters_without_annotations] ":" expression
```

<a id="section-1"></a>

## 8.7.1. def

```text
def name(parameters):
    suite
```

函数定义是一条可执行语句。它执行时会在当前局部命名空间中将函数名称绑定到一个函数对象（函数可执行代码的包装器）。这个函数对象包含对当前全局命名空间的引用，作为函数被调用时所使用的全局命名空间。

函数定义并不会执行函数体；只有当函数被调用时才会执行此操作。

执行定义时求出默认实参的值。函数体只在调用函数时执行。

| 形参 | 接收方式 |
| --- | --- |
| `x` | 必须提供一个位置实参或同名关键字实参 |
| `n=2` | 省略时使用定义时保存的值 |
| `*args` | 将剩余位置实参收集为元组 |
| `**kw` | 将剩余关键字实参收集为字典 |

**程序员注意事项:** 函数属于一等对象。在一个函数内部执行的 "`def`" 语句会定义一个局部函数并可被返回或传递。在嵌套函数中使用的自由变量可以访问包含该 def 语句的函数的局部变量。详情参见[名称的绑定](python-04-scope.zh_CN.md#section-2)。

```python
def square(x):
    return x * x

f = square
square = 3
print(f(square))  # 9
```

在最后一行写 `square(3)` 则会引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)。这时 `square` 的值是整数。遇到同类错误时，检查是否曾用 [`sum`](python-11-builtins.zh_CN.md#api-sum)、[`list`](python-11-builtins.zh_CN.md#api-list) 等函数名保存中间结果。

<a id="section-2"></a>

## 8.7.2. 调用与参数绑定

被调用的表达式必须被求值为一个可调用对象（用户自定义函数、内置函数、内置对象的方法、类对象、类实例的方法以及任何具有 `__call__()` 方法的对象都是可调用对象）。所有参数表达式将在尝试调用前被求值。

如果存在关键字参数，它们会先通过以下操作被转换为位置参数。首先，为正式参数创建一个未填充空位的列表。如果有 N 个位置参数，则它们会被放入前 N 个空位。然后，对于每个关键字参数，使用标识符来确定其对应的空位（如果标识符与第一个正式参数名相同则使用第一个空位，依此类推）。如果空位已被填充，则会引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 异常。否则，将参数值放入空位，进行填充（即使表达式为 `None`，它也会填充空位）。当所有参数处理完毕时，尚未填充的空位将用来自函数定义的相应默认值来填充。 （函数一旦被定义，其默认值就会被计算；因此，当列表或字典这类可变对象被用作默认值时将会被所有未指定相应空位参数值的调用所共享；这种情况通常应当被避免。）如果任何一个未填充空位没有指定默认值，则会引发 `TypeError` 异常。在其他情况下，已填充空位的列表会被作为调用的参数列表。

如果存在比正式参数空位多的位置参数，将会引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 异常，除非有一个正式参数使用了 `*identifier` 句法；在此情况下，该正式参数将接受一个包含了多余位置参数的元组（如果没有多余位置参数则为一个空元组）。

如果任何关键字参数没有与之对应的正式参数名称，将会引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 异常，除非有一个正式参数使用了 `**identifier` 句法，该正式参数将接受一个包含了多余关键字参数的字典（使用关键字作为键而参数值作为与键对应的值），如果没有多余关键字参数则为一个（新的）空字典。

```python
def scale(x, factor=2):
    return x * factor

pair = (4, 3)
print(scale(4), scale(factor=3, x=4), scale(*pair))
```

输出 `8 12 12`。`*pair` 展开可迭代对象，`**mapping` 按键提供关键字实参。缺少必需参数、同一形参被重复绑定或实参过多时引发 `TypeError`。某些内置函数只接受位置实参。

调用前先求出实参表达式的值。位置实参依次占用形参，关键字实参按名称绑定。仍未绑定的可选形参取各自的默认值。下表沿用 `scale` 的定义。

| 调用 | 绑定结果 |
| --- | --- |
| `scale(4, factor=5)` | `x` 为 4，`factor` 为 5，返回 20 |
| `scale(factor=5)` | 缺少 `x` |
| `scale(4, x=5)` | 位置实参和关键字实参都要绑定 `x` |
| `scale(4, n=5)` | 没有名为 `n` 的形参，也没有 `**kw` 接收它 |

后三次调用都在进入函数体之前失败。因此，要在调用时处理这类 `TypeError`，应将调用表达式放入调用方的 [`try`](python-09-errors.zh_CN.md#section-2) 语句。

**对象的修改**　实参传递时不复制列表。在函数内给形参重新赋值，只改变局部绑定。给列表元素赋值则会修改调用者传入的对象。

```python
def adjust(a):
    a[0] += 1
    a = [0]
    return a

values = [3, 7]
other = adjust(values)
print(values, other)  # [4, 7] [0]
```

**仅限关键字的形参**　单独的星号不接收实参。它把右侧的普通形参标为仅限关键字。形参若有默认值，调用时仍可省略。形参若没有默认值，调用者必须提供相应的关键字。

```python
def calibrate(x, *, scale, offset=0):
    return scale * x + offset

options = {"scale": 2, "offset": 1}
print(calibrate(3, scale=2))  # 6
print(calibrate(3, **options))  # 7
```

`calibrate(3, 2)` 把 2 作为位置实参传入，不能绑定到 `scale`，因此引发 `TypeError`。`calibrate(3, scale=2, **options)` 则为 `scale` 提供了两个值，同样在调用时失败。

形参列表不接受仅限位置标记 `/`。实参列表最多可以含有一个 `*expr` 和一个 `**expr`。`f(*a, *b)` 和 `f(**a, **b)` 都会引发 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)。可以先合并要展开的序列，再用一次 `*` 展开。

实参表达式的求值发生在函数体开始执行之前。即使参数绑定最终失败，已经求出的实参和相应的副作用依然保留。以下调用把第一个位置实参交给 `x`，又用关键字给 `x` 提供了另一个值。

```python
seen = []
def mark(n):
    seen.append(n)
    return n

def point(x, y):
    seen.append("body")
    return x, y

try:
    point(mark(1), x=mark(2), y=mark(3))
except TypeError:
    print(seen)  # [1, 2, 3]
```

三个 `mark` 调用都完成，`point` 的语句组一次也没有执行。缺失必需形参和给同一形参多次提供值都属于调用时的 `TypeError`。在 `def` 中把两个形参取成同名则是定义本身的 `SyntaxError`。

<a id="section-3"></a>

## 8.7.3. return

`return [expression]`

结束当前调用并把值交给调用者。裸 return 和到达函数末尾都返回 None。逗号分隔的多个结果构成元组。含 yield 的函数遵循[生成器函数](python-08-functions.zh_CN.md#section-6)规则。

```python
def split(n):
    return n // 60, n % 60

minutes, seconds = split(125)
print(minutes, seconds)  # 2 5
```

[`print`](python-11-builtins.zh_CN.md#api-print) 把结果写到屏幕上。若后续计算还要用到结果，应通过 [`return`](python-06-statements.zh_CN.md#section-6) 传出。例如上例如果改用 `print(n // 60, n % 60)` 并省略 `return`，屏幕上仍会显示两个数，调用者却无法把 [`None`](python-12-constants.zh_CN.md#api-None) 解包成两个变量。

<a id="section-4"></a>

## 8.7.4. lambda

`lambda parameters: expression`

lambda 表达式（有时称为 lambda 构型）被用于创建匿名函数。表达式 `lambda parameters: expression` 会产生一个函数对象。该未命名对象的行为类似于用以下方式定义的函数：

```text
def <lambda>(parameters):
    return expression
```

请注意通过 lambda 表达式创建的函数不能包含语句或标注。

函数也可以用作实参。下面的 `difference` 在两个端点调用同一个函数，返回两个函数值之差。传入 `lambda` 时不加调用括号。

```python
def difference(f, a, b):
    return f(b) - f(a)

print(difference(lambda x: x*x, 2, 5))  # 21
```

`lambda` 的函数体只能是表达式，其中的条件表达式可在两种返回值之间选择。`lambda x: x if x >= 0 else -x` 的条件在每次调用时求值。若写成 `(lambda x: x) if keep else (lambda x: -x)`，则在求整个表达式时就选择了函数，此后 `keep` 的变化不会影响先前取得的函数对象。

<a id="section-5"></a>

## 8.7.5. 默认值与可变参数

当一个或多个形参具有形参 `=` 表达式这样的形式时，该函数就被称为具有“默认形参值”。对于一个具有默认值的形参，其对应的实参可以在调用中被省略，在此情况下会用形参的默认值来替代。如果一个形参具有默认值，后续所有在 "`*`" 之前的形参也必须具有默认值。这个句法限制并未在语法中明确表达。

**默认形参值会在执行函数定义时按从左至右的顺序被求值。** 这意味着当函数被定义时将对表达式求值一次，相同的“预计算”值将在每次调用时被使用。这一点在默认形参为可变对象，例如列表或字典的时候尤其需要重点理解：如果函数修改了该对象（例如向列表添加了一项），则实际上默认形参值也会被修改。这通常不是人们所想要的。绕过此问题的一个方法是使用 [`None`](python-12-constants.zh_CN.md#api-None) 作为默认值，并在函数体中显式地对其进行测试，例如：

```text
def whats_on_the_telly(penguin=None):
    if penguin is None:
        penguin = []
    penguin.append("property of the zoo")
    return penguin
```

`*args` 将多余的位置实参收集为元组。`**kwargs` 将剩余的关键字实参收集为字典。单独的 `*` 后面的形参只能按关键字传入。

```python
def add_item(item, *, items=None):
    if items is None:
        items = []
    items.append(item)
    return items

print(add_item(4))  # [4]
```

上例中 `add_item(4, [])` 引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)，因为 `items` 只能以关键字传递。写成 `add_item(4, items=[])` 即可。即使传入空列表，`items is None` 也为假，因此函数会保留调用者提供的列表。

```python
def total(first, *rest, **options):
    value = first + sum(rest)
    if "factor" in options:
        value *= options["factor"]
    return value

print(total(4))                      # 4
print(total(4, 2, 1, factor=3))       # 21
```

第一次调用中 `rest` 是空元组，`options` 是空字典。第二次调用中它们分别是 `(2, 1)` 和 `{'factor': 3}`。若函数只允许 `factor` 一个选项，显式声明这个形参能让解释器发现拼写错误。

<a id="section-6"></a>

## 8.7.6. 生成器函数

```text
yield_expr ::= "yield" [expression_list | "from" expression]
```

含 [`yield`](python-06-statements.zh_CN.md#section-6) 的函数在调用时返回生成器迭代器。首次请求元素时函数体开始执行。每个 `yield` 保存局部绑定和恢复位置，直至下次请求。生成器返回或执行到末尾时，迭代结束。

```python
def down(n):
    while n:
        yield n
        n -= 1

g = down(3)
print(next(g), list(g))  # 3 [2, 1]
```

此后 `list(g)` 为 `[]`。再次遍历同一组数需要重新调用 `down(3)`。若只需要总和，可把生成器直接传给 [`sum`](python-11-builtins.zh_CN.md#api-sum)，避免同时保存所有项。

```python
def squares(n):
    for k in range(1, n + 1):
        yield k * k

print(sum(squares(4)))  # 30
```

**实现说明**　此处的 [next](python-11-builtins.zh_CN.md) 只接受一个参数。迭代器耗尽时可以捕获 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration)。若只是按顺序处理所有项，[`for`](python-07-flow.zh_CN.md#section-2) 自行处理迭代结束。

`yield from iterable` 将后续的取值请求交给另一个可迭代对象。该对象耗尽时，外层生成器从下一条语句继续。空的内层序列不产生任何值。若改为直接 `yield` 这个序列，则只产生一项，即序列对象本身。

```python
def flatten(rows):
    for row in rows:
        yield from row

g = flatten([[1, 2], [], [3, 4]])
print(next(g))   # 1
print(list(g))   # [2, 3, 4]
```

循环每次将取值请求交给不同的行。内层遍历暂停时，外层栈帧仍保留对当前行的引用。内层遍历引发的异常在外层生成器的 `yield from` 表达式处继续传播。

暂停处的 `yield` 表达式还可以接收一个值。[`next`](python-11-builtins.zh_CN.md#api-next) 等效于将 [`None`](python-12-constants.zh_CN.md#api-None) 送入当前暂停点。主动发送一个数、在暂停处引发异常或关闭尚未耗尽的生成器，见[生成器迭代器](python-12-methods.zh_CN.md#section-12)。

<a id="section-7"></a>

## 8.7.7. 装饰器

一个函数定义可以被一个或多个装饰器表达式所包装。当函数被定义时将在包含该函数定义的作用域中对装饰器表达式求值。求值结果必须是一个可调用对象，它会以该函数对象作为唯一参数被唤起。其返回值将被绑定到函数名称而非函数对象。多个装饰器会以嵌套方式被应用。例如以下代码：

```text
@f1(arg)
@f2
def func(): pass
```

大致等价于

```text
def func(): pass
func = f1(arg)(f2(func))
```

不同之处在于原始函数并不会被临时绑定到名称 `func`。

参数和返回值注解见[类型标注](python-16-types.zh_CN.md)。

```python
def twice(f):
    def apply(x):
        return f(f(x))
    return apply

@twice
def step(x):
    return x + 3

print(step(4))  # 10
```

这里的装饰相当于先定义 `step`，再执行 `step = twice(step)`。调用时 `apply` 通过闭包取得原来的函数，先求出 7，再把 7 传给同一函数得到 10。若遗漏 `return apply`，装饰后名称 `step` 将绑定到 [`None`](python-12-constants.zh_CN.md#api-None)。

叠加装饰器时，若 `@outer` 写在 `@inner` 上方，最终绑定的结果为 `outer(inner(function))`。传给 `outer` 的对象就是 `inner` 的返回值。如果一个装饰器负责记录调用，另一个负责重复调用，顺序就会影响计数。记录器在外层时只看到一次请求，在内层时能看到原函数体的两次调用。

多层装饰器按从内向外的顺序应用。对于下例中的两个装饰器，函数创建后执行的绑定相当于 `reading = twice(increment(reading))`。原来的参数列表是否仍然适用，取决于最外层装饰器返回的对象。

```python
def twice(f):
    def wrapped(n):
        return 2 * f(n)
    return wrapped

def increment(f):
    def wrapped(n):
        return f(n) + 1
    return wrapped

@twice
@increment
def reading(n):
    return n

print(reading(3))  # 8
```

先给 3 加 1，再乘 2。交换两条装饰器行，结果变成 7。`twice` 与 `increment` 在定义函数时调用，两个 `wrapped` 则在调用 `reading` 时执行。
