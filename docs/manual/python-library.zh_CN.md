# 库参考

Python 自带了许多内置函数和类。

内置类包含通常被视为语言“核心”部分的数据类型，例如数字和列表。对于这些类型，Python 语言核心定义了字符串的形式，并对它们的语义施加了一些限制，但并未完全定义其语义。

内置对象还包括函数和异常。这些对象可由所有 Python 代码直接使用，无须 `import` 语句。其他对象由模块提供。例如，`abs(x)` 是内置函数调用，`math.fabs(x)` 中的 `math` 则须先用 `import math` 导入。前者也可以取得复数的模，后者只接受实数并返回浮点数。

<a id="section-1"></a>

## 阅读函数签名

`s.index(x[, start[, end]])` 中的方括号表示可选部分。`s.index(3)`、`s.index(3, 2)` 和 `s.index(3, 2, 5)` 分别给出一、二、三个实参。要限定搜索终点而保留默认起点，写作 `s.index(3, 0, 5)`。`s` 表示接收调用的对象。

签名中同时列出多种形式时，选择与实参数量和类型相符的一种。内置函数的形参名有时只用来说明位置。除非明示支持关键字，按位置传递更便于在不同机型之间移植。

单独的星号之后是仅限关键字形参，如 `sorted(values, reverse=True)` 中的 `reverse`。形参名前的星号则表示接收任意多个位置实参。以 `print(*objects, sep=" ", end="\n")` 为例，调用 `print(3, 7, sep=",")` 时，`objects` 对应两个整数，`sep` 指定分隔符。输出为 `3,7`，随后是换行符。

| 写法 | 对象 | 示例 |
| --- | --- | --- |
| `len(obj)` | 内置函数 | `len([4, 5])` 得到 2 |
| `list.pop([i])` | 列表的方法 | `a.pop()` 删除并返回末项 |
| `math.pi` | 模块常量 | `2 * math.pi` 为一周对应的弧度数 |
| `ValueError` | 异常类 | `int("3.5")` 引发此异常 |

原地修改容器的方法通常返回 `None`。有些方法还会取出并返回一个元素，如 `list.pop`。

```python
a = [3, 1]
r = a.sort()
print(r, a)       # None [1, 3]
r = a.pop()
print(r, a)       # 3 [1]
```

文中用 `iterable` 表示可迭代对象，用 `iterator` 表示已经可以调用 `next` 的迭代器。例如，列表能交给 `sum`，却不能直接交给 `next`。同一个生成器交给 `sum` 两次，第二次已经没有任何项可取。参见[迭代协议](python-03-collections.zh_CN.md#section-6)。

<a id="section-2"></a>

## 内置对象

- [内置函数](python-11-builtins.zh_CN.md) 数值转换、迭代、聚合、输入和输出。

- [内置类型](python-12-methods.zh_CN.md) 真值、序列、映射、集合、字符串及其方法。

- [内置常量](python-12-constants.zh_CN.md) 逻辑值、缺失值、省略号和调试常量。

- [内置异常](python-12-types-exceptions.zh_CN.md) 异常类型、产生条件与处理层次。

<a id="section-3"></a>

## 模块

- [数值与随机数](python-numeric.zh_CN.md) [math](python-13-math.zh_CN.md) 和 [random](python-13-random.zh_CN.md)。

- [图形与显示](python-graphics.zh_CN.md) [casioplot](python-14-plot.zh_CN.md)、[turtle](python-15-graph.zh_CN.md) 和 [matplotlib.pyplot](python-15-pyplot.zh_CN.md)。
