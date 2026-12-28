# turtle — 海龟绘图

[CASIO Python](python.zh_CN.md) » turtle — 海龟绘图　|　[上一页](python-14-plot.zh_CN.md)　|　[下一页](python-15-pyplot.zh_CN.md)

**可用性**　Graph 35+E II，OS 3.50 和 3.71。fx-9750GIII 与 fx-9860GIII 的相应版本提供 [casioplot](python-14-plot.zh_CN.md)。

海龟的位置和朝向决定下一次移动的路径。画笔落下时，移动会在路径上留下线条。角度以度为单位。

```python
import turtle as t
for side in range(4):
    t.forward(20)
    t.left(90)
```

## 移动和方向

`turtle.forward(d)`

`turtle.backward(d)`

沿当前朝向前进或后退 d，不改变朝向。简写为 `fd` 和 `bk`，后退也可用 `back`。

`turtle.goto(x, y)`

移至绝对坐标 (x, y)。别名为 `setpos` 和 `setposition`。

`turtle.setx(x)`

`turtle.sety(y)`

只改变横坐标或纵坐标。

`turtle.left(angle)`

`turtle.right(angle)`

向左或向右旋转指定角度。简写为 `lt` 和 `rt`。

`turtle.setheading(angle)`

设定绝对朝向。简写为 `seth`。

`turtle.circle(radius[, extent])`

绘制指定半径的圆。给出 extent 时，仅绘制对应角度的圆弧。

`turtle.home()`

返回原点并恢复初始朝向。

`turtle.position()`

`turtle.xcor()`

`turtle.ycor()`

`turtle.heading()`

分别返回坐标对、横坐标、纵坐标及朝向。`pos` 为 `position` 的简写。

`turtle.distance(x, y)`

`turtle.towards(x, y)`

返回到目标点的距离或指向目标点的方向角。

## 画笔与外观

`turtle.penup()`

`turtle.pendown()`

`turtle.isdown()`

抬笔、落笔或查询是否落笔。`pu`、`up` 表示抬笔，`pd`、`down` 表示落笔。

`turtle.pensize([width])`

`turtle.pencolor([color])`

查询或设置线宽、画笔颜色。`width` 是 `pensize` 的别名。

`turtle.showturtle()`

`turtle.hideturtle()`

`turtle.isvisible()`

显示、隐藏海龟或查询其可见性。前两项简写为 `st`、`ht`。

`turtle.shape([name])`

`turtle.speed([speed])`

查询或设置形状和速度。

`turtle.write(text)`

在当前位置写入文本。

`turtle.clear()`

`turtle.reset()`

清除图形。`reset` 还原海龟状态。

[CASIO Python](python.zh_CN.md) » turtle — 海龟绘图　|　[上一页](python-14-plot.zh_CN.md)　|　[下一页](python-15-pyplot.zh_CN.md)
