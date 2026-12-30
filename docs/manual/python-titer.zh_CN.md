# 11. 迭代器和生成器

大多数容器对象都可以用 `for` 语句遍历。字符串逐次提供字符，列表和元组逐次提供元素，字典逐次提供键。`for` 依照同一种协议从这些不同的对象中获取数据。

<a id="section-1"></a>

## 11.1. 迭代器协议

`for` 语句先在可迭代对象上调用 `iter()`，得到一个迭代器。内置函数 `next()` 从迭代器中取出下一项。没有更多元素时，迭代器引发 `StopIteration`，`for` 捕获这个异常并结束循环。

```pycon
>>> s = "abc"
>>> it = iter(s)
>>> next(it)
'a'
>>> next(it)
'b'
>>> list(it)
['c']
>>> list(it)
[]
>>> list(s)
['a', 'b', 'c']
```

`list(it)` 从迭代器的当前位置开始取值。原来的字符串不变，可以用 `iter(s)` 重新取得一个迭代器。迭代器本身的 `__iter__` 方法返回它自己，`__next__` 方法返回下一项。下面的类逆序访问一个序列。

```python
class Reverse:
    def __init__(self, data):
        self.data = data
        self.index = len(data)

    def __iter__(self):
        return self

    def __next__(self):
        if self.index == 0:
            raise StopIteration
        self.index -= 1
        return self.data[self.index]

rev = Reverse("spam")
print(next(rev))
print(list(rev))
```

第一次调用 `next` 返回 `"m"`，随后 `list` 收集剩余的三个字符，得到 `['a', 'p', 's']`。空序列的起始索引为零，第一次调用便引发 `StopIteration`。

<a id="section-2"></a>

## 11.2. 生成器函数

生成器提供了创建迭代器的另一种方法。生成器函数的写法类似于普通函数，但使用 `yield` 语句逐次产生值。调用生成器函数先得到一个生成器对象，第一次对它调用 `next()` 时才开始执行函数体。

```python
def reverse(data):
    for index in range(len(data) - 1, -1, -1):
        yield data[index]

for char in reverse("golf"):
    print(char)
```

```text
f
l
o
g
```

每次执行到 `yield` 时，函数交出一个值并暂停。下一次调用 `next()` 时，函数从上次暂停的位置恢复执行，保留局部变量和执行状态。函数结束时，生成器自动引发 `StopIteration`。因此不必像 `Reverse` 类那样显式维护索引属性或编写 `__iter__` 和 `__next__` 方法。

生成器还可以在相邻两次迭代之间保存读数。下例按相邻读数之差给出每段用时。

```python
def changes(readings):
    previous = None
    for value in readings:
        if previous is not None:
            yield value - previous
        previous = value

intervals = changes([0, 63, 127, 188])
print(next(intervals))
print(list(intervals))
```

第一次取值返回 `63`，此时 `previous` 仍为 0。下一次请求才执行 `previous = value`。`list` 随后取得 `64` 和 `61`。少于两个读数时，生成器不产生任何值。

<a id="section-3"></a>

## 11.3. 生成器表达式

某些简单的生成器可以写成表达式，语法类似于列表推导式，外层使用圆括号。生成器表达式常用作一个函数的唯一实参，此时可以省略表达式自身的圆括号。下面分别求平方和、两个向量的点积和逆序排列的字符。

```pycon
>>> sum(i*i for i in range(10))
285
>>> xvec = [10, 20, 30]
>>> yvec = [7, 5, 3]
>>> sum(x*y for x, y in zip(xvec, yvec))
260
>>> data = "golf"
>>> list(data[i] for i in range(len(data)-1, -1, -1))
['f', 'l', 'o', 'g']
```

`sum` 逐项累加，生成器无须保留整张乘积表。不过，一个生成器只能消耗一次。若要多次使用同一批结果，可以分别创建生成器，也可以将结果存入列表。

```python
errors = [-3, 1, 0, 2]
squares = (e * e for e in errors)
print(sum(squares))
print(sum(squares))
print(max(abs(e) for e in errors))
```

第一次求和得到 `14`，第二次对已耗尽的迭代器求和得到 `0`。最后一行创建了新的生成器。

<a id="section-4"></a>

## 11.4. 组合迭代器

`map` 将函数依次应用于输入项，`zip` 同时从多个可迭代对象中取出各一项，组成元组。两者都返回迭代器，可以将一个迭代器的输出直接传给另一个。

```python
times = [8, 10, 12, 14]
raw = ["12", "16", "19"]
for hour, temp in zip(times, map(int, raw)):
    print(hour, temp)
```

`zip` 在其中一个输入耗尽时停止。温度只有三项，因而没有 14 时的输出。若程序要求每个时刻都对应一个读数，可在迭代前比较这两个列表的长度。对于长度事先未知的输入，参阅[处理一批数据](python-sample.zh_CN.md)。
