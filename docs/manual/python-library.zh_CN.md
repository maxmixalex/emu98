# 库参考

内置函数、类型和异常可直接使用。模块中的函数和常量需要先导入。本参考按用途分组。若已知模块名称，可用[模块索引](python-modules.zh_CN.md)。

<a id="section-1"></a>

## 阅读函数签名

`range(start, stop[, step])` 表示前两个实参必需，第三个实参可选。`range(2, 8)` 与 `range(2, 8, 1)` 等价。方括号是手册记法，调用时不输入。`list.append(x)` 表示列表实例的方法，写成 `values.append(x)`。

签名中同时列出多种形式时，选择与实参数量和类型相符的一种。内置函数的形参名有时只用来说明位置。除非明示支持关键字，按位置传递更便于在不同机型之间移植。

单独的星号将位置参数与仅限关键字传入的形参分开。调用 `sorted(values, reverse=True)` 时，首个实参选择输入，`reverse` 指定排序方向。紧跟名称的星号则表示接收多个实参。例如 `print(3, 7, sep=",")` 传入两个对象和一个关键字实参，屏幕上显示 `3,7`。

| 写法 | 对象 | 示例 |
| --- | --- | --- |
| `len(obj)` | 内置函数 | `len([4, 5])` 得到 2 |
| `list.pop([i])` | 列表的方法 | `a.pop()` 删除并返回末项 |
| `math.pi` | 模块常量 | `2 * math.pi` 为一周对应的弧度数 |
| `ValueError` | 异常类 | `int("3.5")` 引发此异常 |

方法原地修改容器时，返回值和修改后的内容是两件事。下面的调用演示了这种区别。各次操作后，名称 `a` 仍然指向原列表。

```python
a = [3, 1]
r = a.sort()
print(r, a)       # None [1, 3]
r = a.pop()
print(r, a)       # 3 [1]
```

签名中方括号表示该部分可以省略。以 `s.index(x[, start[, end]])` 为例，`s.index(3)`、`s.index(3, 2)` 和 `s.index(3, 2, 5)` 分别给出一、二、三个实参。要从末尾限制搜索范围而保留默认起点，仍需为中间的位置写出 `0`。方法名前的 `s` 是接收这个调用的对象，无须再作为实参传入。

文中用 `iterable` 表示可迭代对象，用 `iterator` 表示已经可以调用 `next` 的迭代器。例如，列表能交给 `sum`，却不能直接交给 `next`。同一个生成器交给 `sum` 两次，第二次已经没有任何项可取。参见[迭代协议](python-03-collections.zh_CN.md#section-6)。

<a id="section-2"></a>

## 内置对象

- [内置函数](python-11-builtins.zh_CN.md)
  - 数值转换、迭代、聚合、输入和输出。
- [内置类型](python-12-methods.zh_CN.md)
  - 真值、序列、映射、集合、字符串及其方法。
- [内置常量](python-12-constants.zh_CN.md)
  - 逻辑值、缺失值、省略号和调试常量。
- [内置异常](python-12-types-exceptions.zh_CN.md)
  - 异常类型、产生条件与处理层次。

<a id="section-3"></a>

## 标准库与机型扩展

- [数值与随机数](python-numeric.zh_CN.md)
  - [math](python-13-math.zh_CN.md) 和 [random](python-13-random.zh_CN.md)。
- [图形与显示](python-graphics.zh_CN.md)
  - [casioplot](python-14-plot.zh_CN.md) 以及 Graph 35+E II 的 [turtle](python-15-graph.zh_CN.md) 和 [matplotlib.pyplot](python-15-pyplot.zh_CN.md)。
