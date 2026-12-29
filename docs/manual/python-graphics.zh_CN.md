# 图形与显示

[CASIO Python](python.zh_CN.md) » [库参考](python-library.zh_CN.md) » 图形与显示  |  [上一页](python-13-random.zh_CN.md)  |  [下一页](python-14-plot.zh_CN.md)

## 坐标和状态

| 接口 | 绘图依据 | 适合的任务 |
| --- | --- | --- |
| `casioplot` | 指定像素列、行和颜色 | 字形、点阵、像素级曲线 |
| `turtle` | 当前位置、方向和画笔状态 | 多边形、轨迹、几何构造 |
| `matplotlib.pyplot` | 数据坐标、坐标轴与数据系列 | 折线图、散点图、分布图 |

屏幕坐标自上而下递增，数学坐标通常自下而上递增。使用 `casioplot` 时须自己换算，详见[坐标变换](python-transform.zh_CN.md)。使用 `pyplot` 时应传入原始数据。

## 图形缓冲区

使用 `casioplot` 时，可以在调用 `show_screen` 之前用 `get_pixel` 检查绘制结果。重复绘图前先清除缓冲区，以免上一次画面的点残留在新图中。在 Graph 35+E II 上，复杂图形可选择另外两个模块。

## 模块

- [像素绘图 casioplot](python-14-plot.zh_CN.md)
  - [坐标与颜色](python-14-plot.zh_CN.md#section-1)
  - [绘图函数](python-14-plot.zh_CN.md#section-2)

- [海龟绘图 turtle](python-15-graph.zh_CN.md)
  - [移动和方向](python-15-graph.zh_CN.md#section-1)
  - [画笔与外观](python-15-graph.zh_CN.md#section-2)

- [统计绘图 matplotlib.pyplot](python-15-pyplot.zh_CN.md)
  - [数据系列](python-15-pyplot.zh_CN.md#section-1)
  - [坐标轴、标注与显示](python-15-pyplot.zh_CN.md#section-2)
