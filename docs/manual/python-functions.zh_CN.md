# 5. 定义函数

<a id="section-1"></a>

## 5.1. 斐波那契数列

下列代码创建一个可以输出限定数值内的斐波那契数列函数：

```python
def fib(n):
    """Print a Fibonacci series less than n."""
    a, b = 0, 1
    while a < n:
        print(a, end=' ')
        a, b = b, a+b
    print()
fib(2000)
```

```text
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377 610 987 1597
```

*定义*函数使用关键字 [`def`](python-08-functions.zh_CN.md#section-1)，后跟函数名与括号内的形参列表。函数语句从下一行开始，并且必须缩进。

函数内的第一条语句是字符串时，该字符串就是文档字符串，也称为 *docstring*，详见[文档字符串](python-functions.zh_CN.md#section-7)。利用文档字符串可以自动生成在线文档或打印版文档，还可以让开发者在浏览代码时直接查阅文档；Python 开发者最好养成在代码中加入文档字符串的好习惯。

函数在*执行*时使用函数局部变量符号表，所有函数变量赋值都存在局部符号表中；引用变量时，首先，在局部符号表里查找变量，然后，是外层函数局部符号表，再是全局符号表，最后是内置名称符号表。因此，尽管可以引用全局变量和外层函数的变量，但最好不要在函数内直接赋值（除非是 [`global`](python-06-statements.zh_CN.md#section-8) 语句定义的全局变量，或 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 语句定义的外层函数变量）。

在调用函数时会将实际参数（实参）引入到被调用函数的局部符号表中；因此，实参是使用按值调用来传递的（其中的值始终是对象的引用而不是对象的值）。[^1] 当一个函数调用另外一个函数时，会为该调用创建一个新的局部符号表。

函数定义在当前符号表中把函数名与函数对象关联在一起。解释器把函数名指向的对象作为用户自定义函数。还可以使用其他名称指向同一个函数对象，并访问该函数：

```pycon
>>> f = fib
>>> f(100)
0 1 1 2 3 5 8 13 21 34 55 89
```

如果你用过其他语言，你可能会认为 `fib` 不是函数而是一个过程，因为它没有返回值。 事实上，即使没有 [`return`](python-06-statements.zh_CN.md#section-6) 语句的函数也有返回值，尽管这个值可能相当无聊。 这个值被称为 [`None`](python-12-constants.zh_CN.md#api-None) (是一个内置名称)。 通常解释器会屏蔽单独的返回值 `None`。 如果你确有需要可以使用 [`print()`](python-11-builtins.zh_CN.md#api-print) 查看它：

```pycon
>>> fib(0)
>>> print(fib(0))
None
```

编写不直接输出斐波那契数列运算结果，而是返回运算结果列表的函数也非常简单：

```python
def fib2(n):
    """Return a list containing the Fibonacci series up to n."""
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a+b
    return result
f100 = fib2(100)
print(f100)
```

```text
[0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89]
```

[`return`](python-06-statements.zh_CN.md#section-6) 语句返回函数的值。`return` 语句不带表达式参数时，返回 `None`。函数执行完毕退出也返回 `None`。

语句 `result.append(a)` 调用了列表对象 `result` 的*方法*。 方法是‘从属于’对象的函数，其名称为 `obj.methodname`，其中 `obj` 是某个对象（可以是一个表达式），`methodname` 是由对象的类型定义的方法名称。 不同的类型定义了不同的方法。 不同的类型的方法可以使用相同的名称而不会产生歧义。 （使用*类*可以定义自己的对象类型和方法，参见[类](python-tclasses.zh_CN.md)。） 在示例中显示的方法 [`append()`](python-12-methods.zh_CN.md#api-list.append) 是由列表对象定义的；它会在列表的末尾添加一个新元素。 在本例中它等同于 `result = result + [a]`，但效率更高。

<a id="section-2"></a>

## 5.2. 默认值参数

为参数指定默认值是非常有用的方式。调用函数时，可以使用比定义时更少的参数，例如：

```python
def ask_ok(prompt, retries=4, reminder='Please try again!'):
    while True:
        reply = input(prompt)
        if reply in {'y', 'ye', 'yes'}:
            return True
        if reply in {'n', 'no', 'nop', 'nope'}:
            return False
        retries = retries - 1
        if retries < 0:
            raise ValueError('invalid user response')
        print(reminder)
```

该函数可以用以下方式调用：

- 只给出必选实参：`ask_ok('Do you really want to quit?')`
- 给出一个可选实参：`ask_ok('OK to overwrite the file?', 2)`
- 给出所有实参：`ask_ok('OK to overwrite the file?', 2, 'Come on, only yes or no!')`

本例还使用了关键字 [`in`](python-05-expressions.zh_CN.md#section-4) ，用于确认序列中是否包含某个值。

默认值在*定义*作用域里的函数定义中求值，所以：

```python
i = 5

def f(arg=i):
    print(arg)

i = 6
f()
```

上例输出的是 `5`。

<a id="section-3"></a>

## 5.3. 可变的默认值

重要警告： 默认值只计算一次。默认值为列表、字典或类实例等可变对象时，在以后的调用中会继续使用同一对象。例如，下面的函数会累积后续调用时传递的参数：

```python
def f(a, L=[]):
    L.append(a)
    return L

print(f(1))
print(f(2))
print(f(3))
```

输出结果如下：

```text
[1]
[1, 2]
[1, 2, 3]
```

不想在后续调用之间共享默认值时，应以如下方式编写函数：

```python
def f(a, L=None):
    if L is None:
        L = []
    L.append(a)
    return L
```

<a id="section-4"></a>

## 5.4. 关键字参数

`kwarg=value` 形式的[关键字参数](python-glossary.zh_CN.md#section-3)也可以用于调用函数。函数示例如下：

```python
def parrot(voltage, state='a stiff', action='voom', type='Norwegian Blue'):
    print("-- This parrot wouldn't", action, end=' ')
    print("if you put", voltage, "volts through it.")
    print("-- Lovely plumage, the", type)
    print("-- It's", state, "!")
```

该函数接受一个必选参数 (`voltage`) 和三个可选参数 (`state`, `action` 和 `type`)。 该函数可用下列方式调用：

```text
parrot(1000)
parrot(voltage=1000)
parrot(voltage=1000000, action='VOOOOOM')
parrot(action='VOOOOOM', voltage=1000000)
parrot('a million', 'bereft of life', 'jump')
parrot('a thousand', state='pushing up the daisies')
```

以下调用函数的方式都无效：

```text
parrot()
parrot(voltage=5.0, 'dead')
parrot(110, voltage=220)
parrot(actor='John Cleese')
```

函数调用时，关键字参数必须跟在位置参数后面。所有传递的关键字参数都必须匹配一个函数接受的参数（比如，`actor` 不是函数 `parrot` 的有效参数），关键字参数的顺序并不重要。这也包括必选参数，（比如，`parrot(voltage=1000)` 也有效）。不能对同一个参数多次赋值，下面就是一个因此限制而失败的例子：

```text
def function(a):
    pass

function(0, a=0)
```

第一个实参已传给 `a`，再指定 `a=0` 将引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)。

<a id="section-5"></a>

## 5.5. 任意实参列表与解包

可变参数用于采集传递给函数的所有剩余参数，因此，它们通常在形参列表的末尾。`*args` 形参后的任何形式参数只能是仅限关键字参数，即只能用作关键字参数，不能用作位置参数：

```python
def concat(*args, sep="/"):
    return sep.join(args)
print(concat("earth", "mars", "venus"))
print(concat("earth", "mars", "venus", sep="."))
```

```text
earth/mars/venus
earth.mars.venus
```

函数调用要求独立的位置参数，但实参在列表或元组里时，要执行相反的操作。例如，内置的 [`range()`](python-11-builtins.zh_CN.md#api-range) 函数要求独立的 *start* 和 *stop* 实参。如果这些参数不是独立的，则要在调用函数时，用 `*` 操作符把实参从列表或元组解包出来：

```pycon
>>> list(range(3, 6))
[3, 4, 5]
>>> args = [3, 6]
>>> list(range(*args))
[3, 4, 5]
```

同样，字典可以用 `**` 操作符传递关键字参数：

```python
def parrot(voltage, state='a stiff', action='voom'):
    print("-- This parrot wouldn't", action, end=' ')
    print("if you put", voltage, "volts through it.", end=' ')
    print("E's", state, "!")
d = {"voltage": "four million", "state": "bleedin' demised", "action": "VOOM"}
parrot(**d)
```

```text
-- This parrot wouldn't VOOM if you put four million volts through it. E's bleedin' demised !
```

<a id="section-6"></a>

## 5.6. Lambda 表达式

[`lambda`](python-08-functions.zh_CN.md#section-4) 关键字用于创建小巧的匿名函数。`lambda a, b: a+b` 函数返回两个参数的和。Lambda 函数可用于任何需要函数对象的地方。在语法上，匿名函数只能是单个表达式。在语义上，它只是常规函数定义的语法糖。与嵌套函数定义一样，lambda 函数可以引用包含作用域中的变量：

```python
def make_incrementor(n):
    return lambda x: x + n
f = make_incrementor(42)
print(f(0))
print(f(1))
```

```text
42
43
```

上例用 lambda 表达式返回一个函数。 另一种用法是传入一个小函数作为参数。 例如，[`list.sort()`](python-12-methods.zh_CN.md#api-list.sort) 接受排序键函数 key，它可以是一个 lambda 函数：

```pycon
>>> pairs = [(1, 'one'), (2, 'two'), (3, 'three'), (4, 'four')]
>>> pairs.sort(key=lambda pair: pair[1])
>>> pairs
[(4, 'four'), (1, 'one'), (3, 'three'), (2, 'two')]
```

<a id="section-7"></a>

## 5.7. 文档字符串

以下是文档字符串内容和格式的约定。

第一行应为对象用途的简短摘要。为保持简洁，不要在这里显式说明对象名或类型，因为可通过其他方式获取这些信息（除非该名称碰巧是描述函数操作的动词）。这一行应以大写字母开头，以句点结尾。

文档字符串为多行时，第二行应为空白行，在视觉上将摘要与其余描述分开。后面的行可包含若干段落，描述对象的调用约定、副作用等。

```python
def fib2(n):
    """Return Fibonacci numbers less than n.

    Return a new list on each call. The list is empty for n <= 0.
    """
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a + b
    return result
```

**脚注**

[^1]: 也可以称为*对象引用调用*。如果传递的是可变对象，调用者能看到被调用函数对该对象的改动，例如插入列表的元素。
