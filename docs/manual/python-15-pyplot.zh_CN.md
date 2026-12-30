# 统计绘图 matplotlib.pyplot

**适用机型** Graph 35+E II，OS 3.50 和 3.71。使用 `from matplotlib import pyplot as plt` 导入。模块为一幅图收集数据系列和标注。设置显示范围和网格后，调用 `show` 显示。所有坐标都以数据本身的单位表示。

```python
from matplotlib import pyplot as plt

x = [0, 1, 2, 3]
y = [n * n for n in x]
plt.plot(x, y)
plt.axis([-1, 4, -1, 10])
plt.grid(True)
plt.show()
```

四个点分别为 `(0, 0)`、`(1, 1)`、`(2, 4)` 和 `(3, 9)`。最大值、最小值与坐标轴边界之间预留空间，使端点清晰可见。每个完整示例应分别运行。绘图库代码、数据系列和中间列表共用解释器堆，同时保留多幅图的数据会增加导入或绘图时发生 `MemoryError` 的风险。

| 分类 | 条目 |
| --- | --- |
| 数据系列 | [plot](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.plot) · [scatter](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.scatter) · [bar](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.bar) · [hist](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.hist) · [boxplot](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.boxplot) |
| 坐标轴、标注与显示 | [axis](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.axis) · [grid](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.grid) · [text](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.text) · [arrow](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.arrow) · [show](python-15-pyplot.zh_CN.md#api-matplotlib.pyplot.show) |

<a id="section-1"></a>

## 数据系列

<a id="api-matplotlib.pyplot.plot"></a>

`matplotlib.pyplot.plot(y[, fmt])`

以 `y` 的各个下标为横坐标，添加一个数据系列。`plot([3, 4])` 使用点 `(0, 3)` 和 `(1, 4)`。可以再传一个格式字符串，例如 `plot([3, 4], "o")`。返回 `None`。

`matplotlib.pyplot.plot(x, y[, fmt])`

按输入次序连接各点，返回 `None`。只提供 `y` 时，横坐标从零开始逐项加一。分别提供两个坐标列表时，长度必须相等，否则引发 `ValueError`。传入 `"o"` 等格式字符串可以指定点标记。单个坐标对也可用两个数给出。

只对横坐标排序会破坏配对关系。若要用无序坐标对画函数图，应先按第一分量对完整坐标对排序，再提取两列坐标。若绘制随时间变化的轨迹，即使横坐标递减也要保留原始顺序。

`fmt` 为格式字符串。OS 3.50 接受 `"-"` 表示连线，`"o"`、`"+"` 和 `"."` 指定不同的点标记。颜色字母可放在标记之前，例如 `"ro"`。黑白屏上可用标记形状区分数据系列。格式 `"x"` 在此版本引发 `ValueError`。

<a id="api-matplotlib.pyplot.scatter"></a>

`matplotlib.pyplot.scatter(x, y)`

逐点绘制标记，不连接相邻点，返回 `None`。两个坐标列表必须等长，长度不同会引发 `ValueError`。散点图允许横坐标重复，适合显示同一输入对应的多次独立测量。

<a id="api-matplotlib.pyplot.bar"></a>

`matplotlib.pyplot.bar(x, height[, width])`

在指定的横坐标处绘制柱形。`height` 每项提供一个柱高。两个列表必须等长，否则引发 `ValueError`。可选的宽度以横轴单位计，默认值为 0.8。返回 `None`。调用者在绘图前已确定每一根柱的高度。

```python
from matplotlib import pyplot as plt

values = [2, 1, 2, 3, 2, 1]
faces = [1, 2, 3]
heights = [values.count(k) for k in faces]
plt.bar(faces, heights, 0.6)
plt.show()
```

三根柱的高度依次为 2、3、1。若要显示没有观测值的类别，在计算 `heights` 之前把对应的类别值加入 `faces` 即可。

<a id="api-matplotlib.pyplot.hist"></a>

`matplotlib.pyplot.hist(values[, bins])`

把非空样本分组并添加直方图，返回二元组 `(counts, edges)`。每个频数对应两个相邻边界之间的观测次数。边界列表比频数列表多一项。OS 3.50 默认分为 10 组。传入正整数可等宽分组，传入递增的边界列表可自行指定分界点。

```python
from matplotlib import pyplot as plt

counts, edges = plt.hist([1, 2, 2, 3], 2)
print(counts)
print(edges)
plt.show()
```

频数为 `[1, 3]`，边界为 `[1, 2, 3]`。第一组覆盖 `1 <= x < 2`。第二组包含 2，也包含最右端的 3。将同一组观测值和边界 `[1, 2, 4]` 传给 `hist` 时，第二组更宽，频数不变。在 OS 3.50 上，分组数为零引发 `ValueError`，空样本引发 `IndexError`。

<a id="api-matplotlib.pyplot.boxplot"></a>

`matplotlib.pyplot.boxplot(values)`

添加箱线图，以概括样本的位置和离散程度。参数是原始观测值。箱体表示分布的中间部分，箱内的线标记中位数。返回 `None`。在 OS 3.50 上，空列表引发 `IndexError`。若每个观测值要保留配对的横坐标，使用 `scatter`。

<a id="section-2"></a>

## 坐标轴、标注与显示

<a id="api-matplotlib.pyplot.axis"></a>

`matplotlib.pyplot.axis()`

返回当前坐标范围列表 `[xmin, xmax, ymin, ymax]`。在同一计算中比较多个数据系列时，可先保存这一组数，再显式指定相同的显示窗口。

初始范围是 `[0, 1, 0, 1]`。以 `axis([0, 10, 0, 10])` 设定窗口后再调用 `axis()`，得到 `[0, 10, 0, 10]`。

`matplotlib.pyplot.axis(limits)`

用四个数设置范围。横轴和纵轴都按下界在前、上界在后的顺序给出，函数返回实际采用的四个边界。两端相等时，绘图模块会把区间展开。例如 OS 3.50 上 `axis([0, 0, 1, 2])` 返回 `[-0.05, 0.05, 1, 2]`。

`matplotlib.pyplot.axis(mode)`

`"on"` 和 `"off"` 控制坐标轴是否可见，返回 `None`。`"auto"` 按数据系列计算范围并返回相应列表。比较多次实验时，为各幅图明确指定同一组边界。自动缩放会使不同的振幅占据相近的屏幕高度。

例如横轴取 `[0, 100]`、纵轴取 `[0, 1]`，坐标 `(50, 0.5)` 就在绘图区的中央。把横轴改为 `[40, 60]`，该点仍在中央，而相隔一个横轴单位的两点在图上相距原来的五倍。标注使用的也是这组数据坐标。

<a id="api-matplotlib.pyplot.grid"></a>

`matplotlib.pyplot.grid(visible)`

设置网格的可见性，返回 `None`。传入 `True` 显示网格，传入 `False` 隐藏网格。网格只影响显示，不改变坐标。

<a id="api-matplotlib.pyplot.text"></a>

`matplotlib.pyplot.text(x, y, text)`

在数据坐标 `(x, y)` 处添加字符串，返回 `None`。标签接近边缘时，可扩大坐标轴范围以留出空间。数值标签先用 `str` 或格式字段转换为文本。

<a id="api-matplotlib.pyplot.arrow"></a>

`matplotlib.pyplot.arrow(x, y, dx, dy)`

箭头从 `(x, y)` 指向 `(x + dx, y + dy)`，返回 `None`。若已知终点为 `(u, v)`，最后两个实参应传入差值 `u - x` 和 `v - y`。

若箭头指向一个观测点，可将标注放在点的左上方，从标注附近画到观测点。向下的位移量 `dy` 为负。坐标轴比例不同时，相同的 `dx` 和 `dy` 在屏幕上占据的像素数可能不同。

<a id="api-matplotlib.pyplot.show"></a>

`matplotlib.pyplot.show()`

显示已构造的图。在添加完数据系列和标注后调用。下例让参考线与各次观测共用一组坐标轴。箭头从 `(1, 4)` 指向 `(2, 3)`。

```python
from matplotlib import pyplot as plt

plt.plot([0, 4], [0, 4])
plt.scatter([1, 2, 3], [1, 3, 3])
plt.axis([0, 5, 0, 5])
plt.text(0, 4, "A")
plt.arrow(1, 4, 1, -1)
plt.show()
```
