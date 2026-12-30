# Python 标准库

标准库模块提供数学函数、伪随机数和图形操作。用 `import` 语句引入模块后，可通过模块名访问它的属性。例如，`math.sin` 以弧度为单位计算正弦，`math.pi` 给出圆周率的近似值。

```pycon
>>> import math
>>> math.sin(math.pi / 2)
1.0
```

[内置对象](python-builtins.zh_CN.md)无需导入。关于可选参数及返回值，参阅[阅读函数签名](python-builtins.zh_CN.md#section-1)。

<a id="section-1"></a>

## 模块

- [数值与随机数](python-numeric.zh_CN.md) [math](python-13-math.zh_CN.md) 和 [random](python-13-random.zh_CN.md)。

- [图形与显示](python-graphics.zh_CN.md) [casioplot](python-14-plot.zh_CN.md)、[turtle](python-15-graph.zh_CN.md) 和 [matplotlib.pyplot](python-15-pyplot.zh_CN.md)。

`turtle` 和 `matplotlib.pyplot` 的可用性取决于机型，参阅[可用模块](python-versions.zh_CN.md#section-1)。
