# matplotlib.pyplot — 统计图与曲线

[CASIO Python](python.zh_CN.md) » matplotlib.pyplot — 统计图与曲线　|　[上一页](python-15-graph.zh_CN.md)　|　[下一页](python-16-types.zh_CN.md)

**可用性**　Graph 35+E II，OS 3.50 和 3.71。用 `from matplotlib import pyplot as plt` 导入。以下条目列出计算器的接口。

**内存限制**　导入绘图库也要分配内存。在同一程序中运行大量示例后，导入或绘图可能引发 `MemoryError`。以下示例可作为独立文件运行。

```python
from matplotlib import pyplot as plt
x = [0, 1, 2, 3]
plt.plot(x, [n * n for n in x])
plt.grid(True)
plt.show()
```

## 数据系列

`matplotlib.pyplot.plot(x, y)`

按顺序以线段连接各点。x 和 y 应包含相同数量的坐标。

`matplotlib.pyplot.scatter(x, y)`

在对应坐标处绘制散点，不连接相邻点。

`matplotlib.pyplot.bar(x, height[, width])`

按位置和高度绘制条形图。width 指定条宽。

`matplotlib.pyplot.hist(values[, bins])`

将观测值划分到各区间并绘制直方图。bins 指定区间数。

`matplotlib.pyplot.boxplot(values)`

用箱线图表示样本分布。

## 坐标轴、标注与显示

`matplotlib.pyplot.axis(limits)`

按 `[xmin, xmax, ymin, ymax]` 的顺序指定可见范围。

`matplotlib.pyplot.grid(visible)`

控制网格的显示。

`matplotlib.pyplot.text(x, y, text)`

在给定的数据坐标处标注文本。

`matplotlib.pyplot.arrow(x, y, dx, dy)`

从 (x, y) 绘制箭头。后两个参数给出横向和纵向位移。

`matplotlib.pyplot.show()`

显示当前图形。

[CASIO Python](python.zh_CN.md) » matplotlib.pyplot — 统计图与曲线　|　[上一页](python-15-graph.zh_CN.md)　|　[下一页](python-16-types.zh_CN.md)
