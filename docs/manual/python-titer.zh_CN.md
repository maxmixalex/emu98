# 11. 迭代器和生成器

<a id="section-1"></a>

## 11.1. 迭代器

到目前为止，您可能已经注意到大多数容器对象都可以使用 [`for`](python-07-flow.zh_CN.md#section-2) 语句：

```python
for element in [1, 2, 3]:
    print(element)
for element in (1, 2, 3):
    print(element)
for key in {'one':1, 'two':2}:
    print(key)
for char in "123":
    print(char)
```

这种访问风格清晰、简洁又方便。 迭代器的使用非常普遍并使得 Python 成为一个统一的整体。 在幕后，`for` 语句会在容器对象上调用 [`iter()`](python-11-builtins.zh_CN.md#api-iter)。 该函数返回一个定义了 `__next__()` 方法的迭代器对象，此方法将逐一访问容器中的元素。 当元素用尽时，`__next__()` 将引发 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration) 异常来通知终止 `for` 循环。 你可以使用 [`next()`](python-11-builtins.zh_CN.md#api-next) 内置函数来调用 `__next__()` 方法；这个例子显示了它的运作方式：

```pycon
>>> s = 'abc'
>>> it = iter(s)
>>> next(it)
'a'
>>> next(it)
'b'
>>> next(it)
'c'
>>> next(it)
StopIteration
```

了解了迭代器协议背后的机制后，就可以轻松地为你的类添加迭代器行为了。 定义 [`__iter__()`](python-03-collections.zh_CN.md#section-6) 方法用于返回一个带有 [`__next__()`](python-03-collections.zh_CN.md#section-6) 方法的对象。 如果类已定义了 `__next__()`，那么 `__iter__()` 可以简单地返回 `self`:

```python
class Reverse:
    """Iterate over a sequence backwards."""
    def __init__(self, data):
        self.data = data
        self.index = len(data)

    def __iter__(self):
        return self

    def __next__(self):
        if self.index == 0:
            raise StopIteration
        self.index = self.index - 1
        return self.data[self.index]

rev = Reverse('spam')
for char in rev:
    print(char)
```

```text
m
a
p
s
```

<a id="section-2"></a>

## 11.2. 生成器

生成器是一个用于创建迭代器的简单而强大的工具。 它们的写法类似于标准的函数，但当它们要返回数据时会使用 [`yield`](python-06-statements.zh_CN.md#section-6) 语句。 每次在生成器上调用 [`next()`](python-11-builtins.zh_CN.md#api-next) 时，它会从上次离开的位置恢复执行（它会记住上次执行语句时的所有数据值）。 一个显示如何非常容易地创建生成器的示例如下：

```python
def reverse(data):
    for index in range(len(data)-1, -1, -1):
        yield data[index]

for char in reverse('golf'):
    print(char)
```

```text
f
l
o
g
```

可以用生成器来完成的任何功能同样可以通过前一节所描述的基于类的迭代器来完成。 但生成器的写法更为紧凑，因为它会自动创建 [`__iter__()`](python-03-collections.zh_CN.md#section-6) 和 [`__next__()`](python-03-collections.zh_CN.md#section-6) 方法。

另一个关键特性是局部变量和执行状态会在多次调用之间自动保存。 这使得该函数相比使用 `self.index` 和 `self.data` 等实例变量的方式更易编写且更为清晰。

除了会自动创建方法和保存程序状态，当生成器终结时，它们还会自动引发 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration)。 这些特性结合在一起，使得创建迭代器能与编写常规函数一样容易。

<a id="section-3"></a>

## 11.3. 生成器表达式

某些简单的生成器可以写成简洁的表达式代码，所用语法类似列表推导式，但外层为圆括号而非方括号。 这种表达式被设计用于生成器将立即被外层函数所使用的情况。 生成器表达式相比完整的生成器更紧凑但较不灵活，相比等效的列表推导式则更为节省内存。

```pycon
>>> sum(i*i for i in range(10))
285

>>> xvec = [10, 20, 30]
>>> yvec = [7, 5, 3]
>>> sum(x*y for x,y in zip(xvec, yvec))
260

>>> data = 'golf'
>>> list(data[i] for i in range(len(data)-1, -1, -1))
['f', 'l', 'o', 'g']
```

当生成器表达式是函数的唯一实参时，可以省去外层的一对圆括号。下面两种写法等价。

```pycon
>>> sum((i*i for i in range(10)))
285
>>> sum(i*i for i in range(10))
285
```

<a id="section-4"></a>

## 11.4. 组合迭代器

[`map`](python-11-builtins.zh_CN.md#api-map) 将函数依次应用于输入项，[`zip`](python-11-builtins.zh_CN.md#api-zip) 同时从多个可迭代对象中取出各一项，组成元组。两者都返回迭代器，可以将一个迭代器的输出直接传给另一个。

```python
times = [8, 10, 12, 14]
raw = ["12", "16", "19"]
for hour, temp in zip(times, map(int, raw)):
    print(hour, temp)
```

`zip` 在其中一个输入耗尽时停止。温度只有三项，因而没有 14 时的输出。若程序要求每个时刻都对应一个读数，可在迭代前比较这两个列表的长度。对于长度事先未知的输入，参阅[处理一批数据](python-sample.zh_CN.md)。
