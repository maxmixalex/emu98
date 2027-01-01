# 图形与显示

三个绘图模块分别在像素、海龟和数据坐标系中工作。若用它们各画一个边长为 16 的正方形，屏幕上得到的图形并不总是一样大。像素绘图的每条边跨过 16 个像素间隔，海龟向前移动 16 个单位，数据图上 16 个单位的长度则取决于当前坐标轴的刻度。

- [casioplot - 像素绘图](python-14-plot.zh_CN.md)
  - [坐标与颜色](python-14-plot.zh_CN.md#section-1)
  - [绘图函数](python-14-plot.zh_CN.md#section-2)
  - [示例 - 矩形的可见面积](python-14-plot.zh_CN.md#section-3)
  - [常见问题](python-14-plot.zh_CN.md#section-4)
- [turtle - 海龟绘图](python-15-graph.zh_CN.md)
  - [教程](python-15-graph.zh_CN.md#section-1)
  - [移动和方向](python-15-graph.zh_CN.md#section-2)
  - [画笔与外观](python-15-graph.zh_CN.md#section-3)
  - [示例 - 绘制不连续的路径](python-15-graph.zh_CN.md#section-4)
- [matplotlib.pyplot - 统计绘图](python-15-pyplot.zh_CN.md)
  - [数据系列](python-15-pyplot.zh_CN.md#section-1)
  - [坐标轴、标注与显示](python-15-pyplot.zh_CN.md#section-2)

<a id="section-1"></a>

## 坐标和状态

| 接口 | 绘图依据 | 适合的任务 |
| --- | --- | --- |
| [`casioplot`](python-14-plot.zh_CN.md) | 指定像素列、行和颜色 | 字形、点阵、像素级曲线 |
| [`turtle`](python-15-graph.zh_CN.md) | 当前位置、方向和画笔状态 | 多边形、轨迹、几何构造 |
| [`matplotlib.pyplot`](python-15-pyplot.zh_CN.md) | 数据坐标、坐标轴与数据系列 | 折线图、散点图、分布图 |

屏幕坐标自上而下递增，数学坐标通常自下而上递增。使用 [`casioplot`](python-14-plot.zh_CN.md) 时须自己换算，详见[坐标变换](python-transform.zh_CN.md)。使用 `pyplot` 时应传入原始数据。

同一个坐标 `(3, 4)` 在三个接口中的含义不同。对 [`casioplot`](python-14-plot.zh_CN.md)，它选择缓冲区自左数第四列、自上数第五行的像素。从原点出发的海龟则可以向右移动三个单位，再向上移动四个单位到达该点。若把它画在坐标轴上，还需要知道当前显示范围才能确定其屏幕位置。

| 项目 | [`casioplot`](python-14-plot.zh_CN.md) | [`turtle`](python-15-graph.zh_CN.md) | [`matplotlib.pyplot`](python-15-pyplot.zh_CN.md) |
| --- | --- | --- | --- |
| 原点 | 左上角像素 | 海龟初始位置 | 在图中的位置取决于坐标轴范围 |
| 纵坐标增大方向 | 向下 | 向上 | 纵轴范围递增时向上 |
| 连接两点 | 自行写入沿线像素 | 落笔后移动 | 用 `plot` 添加折线系列 |

<a id="section-2"></a>

## 图形缓冲区

[`casioplot`](python-14-plot.zh_CN.md) 在内存中保存绘图结果。可以先用 `get_pixel` 读取绘图缓冲区中的像素，再调用 `show_screen` 显示。绘制下一幅图前，用 `clear_screen` 清空缓冲区。[`turtle`](python-15-graph.zh_CN.md) 和 [`matplotlib.pyplot`](python-15-pyplot.zh_CN.md) 的可用性见[模块支持情况](python-versions.zh_CN.md)。

**示例**　画一个以 `(64, 32)` 为中心的十字。横竖两笔各长九个像素，共用交点，黑色区域共有 17 个像素。

```python
import casioplot as cp

cp.clear_screen()
for d in range(-4, 5):
    cp.set_pixel(64 + d, 32)
    cp.set_pixel(64, 32 + d)
print(cp.get_pixel(64, 32))
print(cp.get_pixel(65, 33))
cp.show_screen()
```

`(64, 32)` 位于两笔的交点，读回的是黑色。`(65, 33)` 在交点右下一格，不属于任何一笔，读回的是白色。坐标超出绘图范围时，函数返回 `None`。白色与越界的区别在沿一条直线寻找黑点时很有用。遇到白色，搜索还可以继续。若已越过右边界，再向右走就不会遇到可见的点了。
