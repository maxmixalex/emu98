# 15. Graph 35+E II 扩展绘图库

**适用范围**　Graph 35+E II 的 OS 3.50 和 3.71。同期的国际版 fx-9750GIII 与 fx-9860GIII 使用 `casioplot` 直接绘图。

## turtle

`import turtle as t`

海龟有位置、朝向与画笔状态。落笔时移动会沿路径绘制线条，转向只改变朝向。坐标属于海龟绘图空间。

| 操作 | 函数 |
| --- | --- |
| 移动 | `forward(d)`、`backward(d)`、`goto(x, y)`、`setx(x)`、`sety(y)`、`home()`、`circle(r)` |
| 方向 | `left(a)`、`right(a)`、`setheading(a)`、`heading()`、`towards(x, y)` |
| 坐标 | `position()`、`xcor()`、`ycor()`、`distance(x, y)` |
| 画笔与可见性 | `penup()`、`pendown()`、`isdown()`、`pensize`、`pencolor`、`showturtle()`、`hideturtle()`、`isvisible()` |

```python
import turtle as t
for side in range(4):
    t.forward(20)
    t.left(90)
```

## pyplot

`from matplotlib import pyplot as plt`

本模块实现一组绘图接口。`plot` 连接样本点，`scatter` 绘制散点，`bar` 绘制条形图，`hist` 将观测值分组，`boxplot` 概括分布。`axis` 与 `grid` 控制坐标轴和网格，`text` 与 `arrow` 用于标注。`show()` 显示图形。

```python
from matplotlib import pyplot as plt
plt.plot([0, 1, 2], [0, 1, 4])
plt.show()
```

[目录](python.zh_CN.md)　[‹ casioplot 模块](python-14-plot.zh_CN.md)　[注解与静态分析 ›](python-16-types.zh_CN.md)
