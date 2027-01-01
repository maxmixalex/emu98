# Python 标准库

这份库参考手册介绍了随 Python 一同分发的标准库。它还描述了通常包含在 Python 发行版中的一些可选组件。

[Python 语言参考手册](python-language.zh_CN.md)描述了 Python 语言的具体句法和语义，而 [Python 内置对象参考](python-builtins.zh_CN.md)则描述了内置函数。

Python 的标准库非常庞大，所提供的功能涉及范围十分广泛。这个库包含了内置模块（以 C 编写），使得 Python 程序员能够访问系统功能。此外还包含以 Python 编写的模块，为日常编程中出现的许多问题提供了标准化的解决方案。其中有些模块经过专门设计，通过将特定平台特性抽象化为平台中立的 API 来鼓励和提升 Python 程序的可移植性。

计算器上的 MicroPython 只提供 CPython 标准库的一部分。下文列出计算器可用的函数与常量，并一并介绍计算器的绘图模块。[`turtle`](python-15-graph.zh_CN.md) 和 [`matplotlib.pyplot`](python-15-pyplot.zh_CN.md) 的可用性取决于机型，参阅[可用模块](python-versions.zh_CN.md#section-1)。

- [数字和数学模块](python-numeric.zh_CN.md)
  - [math - 数学函数](python-13-math.zh_CN.md)
  - [random - 生成伪随机数](python-13-random.zh_CN.md)

- [图形与显示](python-graphics.zh_CN.md)
  - [casioplot - 像素绘图](python-14-plot.zh_CN.md)
  - [turtle - 海龟绘图](python-15-graph.zh_CN.md)
  - [matplotlib.pyplot - 统计绘图](python-15-pyplot.zh_CN.md)
