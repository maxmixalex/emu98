# 库参考

[CASIO Python](python.zh_CN.md) » 库参考  |  [上一页](python-18-debug.zh_CN.md)  |  [下一页](python-11-builtins.zh_CN.md)

内置函数、类型和异常可直接使用。模块中的函数和常量需要先导入。本参考按用途分组。若已知模块名称，可用[模块索引](python-modules.zh_CN.md)。

## 阅读函数签名

`range(start, stop[, step])` 表示前两个实参必需，第三个实参可选。`range(2, 8)` 与 `range(2, 8, 1)` 等价。方括号是手册记法，调用时不输入。`list.append(x)` 表示列表实例的方法，写成 `values.append(x)`。

签名中同时列出多种形式时，选择与实参数量和类型相符的一种。内置函数的形参名有时只用来说明位置。除非明示支持关键字，按位置传递更便于在不同机型之间移植。

## 内置对象

- [内置函数](python-11-builtins.zh_CN.md)
  - 数值转换、迭代、聚合、输入和输出。
- [内置类型](python-12-methods.zh_CN.md)
  - 真值、序列、映射、集合、字符串及其方法。
- [内置异常](python-12-types-exceptions.zh_CN.md)
  - 异常类型、产生条件与处理层次。

## 标准库与机型扩展

- [数值与随机数](python-numeric.zh_CN.md)
  - [math](python-13-math.zh_CN.md) 和 [random](python-13-random.zh_CN.md)。
- [图形与显示](python-graphics.zh_CN.md)
  - [casioplot](python-14-plot.zh_CN.md) 以及 Graph 35+E II 的 [turtle](python-15-graph.zh_CN.md) 和 [matplotlib.pyplot](python-15-pyplot.zh_CN.md)。
