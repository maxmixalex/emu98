# 海龟绘图 turtle

**适用机型** Graph 35+E II，OS 3.50 和 3.71。使用 `import turtle as t` 导入。三个机型共用的像素绘图接口见 [casioplot](python-14-plot.zh_CN.md)。

模块维护一只海龟。命令可改变位置、朝向、画笔状态或已有的图形。初始位置为 `(0, 0)`。朝向 0 指向右方，90 指向上方，角度单位为度。落笔移动会留下线条，抬笔后可以移动而不画线。移动和转向命令返回 `None`，查询函数读取操作后的状态。

```python
import turtle as t

t.reset()
for side in range(4):
    t.forward(20)
    t.left(90)
print(t.position(), t.heading())
```

正方形有四条等长的边，每个外角为 90 度。第四次转向后，海龟正好转过一周，位置和朝向都回到起始状态。下列命令的简写和全名操作同一只海龟。

<a id="section-1"></a>

## 移动和方向

<a id="api-turtle.forward"></a>

`turtle.forward(d)`

<a id="api-turtle.fd"></a>

`turtle.fd(d)`

沿当前朝向移动距离 `d`。朝向为 0 时，前进 5 个单位会让横坐标增加 5，纵坐标不变。距离为负时反向移动，海龟的朝向不变。

<a id="api-turtle.backward"></a>

`turtle.backward(d)`

<a id="api-turtle.back"></a>

`turtle.back(d)`

<a id="api-turtle.bk"></a>

`turtle.bk(d)`

沿当前朝向的反方向移动。`forward(d)` 后立即调用 `backward(d)` 会沿原线段返回，原来画出的线仍保留。

<a id="api-turtle.goto"></a>

`turtle.goto(x, y)`

<a id="api-turtle.setpos"></a>

`turtle.setpos(x, y)`

<a id="api-turtle.setposition"></a>

`turtle.setposition(x, y)`

移到绝对坐标 `(x, y)`，保持原朝向。落笔时会连接原位置和新位置。若要另起一条路径，移动前抬笔，到达目标点后再落笔。

<a id="api-turtle.setx"></a>

`turtle.setx(x)`

<a id="api-turtle.sety"></a>

`turtle.sety(y)`

只替换一个坐标，保留另一个坐标及朝向。落笔时 `setx` 画水平线，`sety` 画竖直线。依次执行这两条命令得到两条互相垂直的线段，直接调用 `goto` 则连接起点和终点。

<a id="api-turtle.left"></a>

`turtle.left(angle)`

<a id="api-turtle.lt"></a>

`turtle.lt(angle)`

<a id="api-turtle.right"></a>

`turtle.right(angle)`

<a id="api-turtle.rt"></a>

`turtle.rt(angle)`

原地转向。正角度左转为逆时针，正角度右转为顺时针。绘制正 `n` 边形时，每走完一条边，转过外角 `360 / n`。

<a id="api-turtle.setheading"></a>

`turtle.setheading(angle)`

<a id="api-turtle.seth"></a>

`turtle.seth(angle)`

设置绝对朝向，与此前如何转动无关。从 30 度出发，`left(90)` 得到 120 度，`setheading(90)` 得到 90 度，两者都不改变位置。

<a id="api-turtle.circle"></a>

`turtle.circle(radius[, extent])`

画圆或圆弧。当前位置是圆上的点。半径为正时，圆心位于海龟左侧一个半径处。省略 `extent` 时画完整一周。从原点面向右方画半径为 5 的四分之一圆，终点为 `(5, 5)`，朝向上方。

```python
import turtle as t

t.reset()
t.speed(0)
t.circle(5, 90)
print(t.position())  # (5, 5)
print(t.heading())   # 90
```

<a id="api-turtle.home"></a>

`turtle.home()`

回到原点并把朝向恢复为零。若不希望留下返回路径，先抬笔。若还需擦除图形，使用 `reset`。

<a id="api-turtle.position"></a>

`turtle.position()`

<a id="api-turtle.pos"></a>

`turtle.pos()`

返回当前位置的坐标对 `(x, y)`。保存为 `p` 后，可用 `goto(*p)` 回到这个位置。若还要恢复朝向，须另外保存 `heading()` 的结果。

<a id="api-turtle.xcor"></a>

`turtle.xcor()`

<a id="api-turtle.ycor"></a>

`turtle.ycor()`

分别返回当前横坐标或纵坐标。查询不会移动海龟。

<a id="api-turtle.heading"></a>

`turtle.heading()`

返回以度为单位的朝向。从初始朝向执行 `left(90)` 和 `forward(5)` 后，纵坐标增加 5。此方向与像素缓冲区行号的增长方向相反。

<a id="api-turtle.distance"></a>

`turtle.distance(x, y)`

返回当前位置到指定点的直线距离。在原点调用 `distance(3, 4)` 得到 5。查询不会移动海龟。

<a id="api-turtle.towards"></a>

`turtle.towards(x, y)`

返回从当前位置指向目标点的角度。把结果传给 `setheading` 即可朝向目标点。距离为零时没有唯一方向，须先检查距离。

```python
import turtle as t

t.reset()
t.penup()
t.goto(3, 4)
d = t.distance(3, 9)
if d:
    t.setheading(t.towards(3, 9))
    t.pendown()
    t.forward(d)
print(t.position(), t.heading())  # (3, 9) 90
```

<a id="section-2"></a>

## 画笔与外观

<a id="api-turtle.penup"></a>

`turtle.penup()`

<a id="api-turtle.pu"></a>

`turtle.pu()`

<a id="api-turtle.up"></a>

`turtle.up()`

抬起画笔。移动仍会改变位置，沿圆弧移动仍可改变朝向，但不会画出连接线。

<a id="api-turtle.pendown"></a>

`turtle.pendown()`

<a id="api-turtle.pd"></a>

`turtle.pd()`

<a id="api-turtle.down"></a>

`turtle.down()`

落下画笔，后续移动会留下线条。初始状态为落笔。落笔不会补画此前跳过的路径。

<a id="api-turtle.isdown"></a>

`turtle.isdown()`

落笔时返回 `True`。绘图函数可先保存该状态，抬笔移动，在返回前恢复原状态。

<a id="api-turtle.pensize"></a>

`turtle.pensize([width])`

<a id="api-turtle.width"></a>

`turtle.width([width])`

无参数时返回线宽，初始值为 1。给出宽度后，后续笔画使用新宽度。在 OS 3.50 上，宽度为负时引发 `ValueError`。宽度可设为零，随后查询也返回零。

<a id="api-turtle.pencolor"></a>

`turtle.pencolor()`

`turtle.pencolor(color)`

`turtle.pencolor(r, g, b)`

查询或设置画笔颜色。初始 RGB 分量为 `(0, 0, 0)`。分量使用 0 至 1 的归一化值。可分别传入三个分量，也可传三元组或 `"red"` 等颜色名。查询返回保存的分量。屏幕以黑白两色显示这些颜色。

在 OS 3.50 上，`pencolor((1, 1, 1))` 选择白色，传入 `pencolor((255, 255, 255))` 则引发 `ValueError`。后一种三元组适用于 [casioplot 的颜色范围](python-14-plot.zh_CN.md#section-1)。

<a id="api-turtle.showturtle"></a>

`turtle.showturtle()`

<a id="api-turtle.st"></a>

`turtle.st()`

<a id="api-turtle.hideturtle"></a>

`turtle.hideturtle()`

<a id="api-turtle.ht"></a>

`turtle.ht()`

显示或隐藏海龟图标。隐藏图标可以看清线条终点。图标隐藏时，画笔仍可绘图。

<a id="api-turtle.isvisible"></a>

`turtle.isvisible()`

图标可见时返回 `True`。海龟初始可见。图标是否可见与画笔是否落下是独立的状态。

<a id="api-turtle.shape"></a>

`turtle.shape([name])`

返回当前形状或设置新形状。默认值为 `"classic"`。使用 `"turtle"` 切换到海龟图标。OS 3.50 对 `"arrow"`、`"square"` 和 `"circle"` 等名称引发 `ValueError`。

<a id="api-turtle.speed"></a>

`turtle.speed([speed])`

返回当前速度或设置后续命令的速度。初始值为 5。若希望直接显示结果，使用 `speed(0)` 跳过中间移动过程。OS 3.50 上将速度设为 11 或 −1 后，查询结果为 0。

<a id="api-turtle.write"></a>

`turtle.write(text)`

在当前位置写文本标签。显示数值时先转换为字符串。若标签和图形之间需要留白，移到标签位置前先抬笔。

<a id="api-turtle.clear"></a>

`turtle.clear()`

擦除图形，保留当前位置和朝向。新图可以从前一幅图的终点开始。

<a id="api-turtle.reset"></a>

`turtle.reset()`

擦除图形并恢复初始状态。重新运行假定从原点出发、朝向为零且已落笔的示例前，先执行该命令。

<a id="section-3"></a>

## 绘制不连续的路径

绘制单个图案的函数可以保留调用方的位置、朝向和画笔状态。下例回到原位置之前先抬笔。若先移动再抬笔，就会多出一条连线。

```python
import turtle as t

def triangle(x, y):
    p = t.pos()
    heading = t.heading()
    down = t.isdown()
    t.penup()
    t.goto(x, y)
    t.seth(0)
    t.pendown()
    for i in range(3):
        t.fd(12)
        t.lt(120)
    t.penup()
    t.goto(*p)
    t.seth(heading)
    if down:
        t.pendown()

t.reset()
t.speed(0)
triangle(-20, -6)
triangle(6, -6)
```

两个三角形之间没有连线。各次调用都让第一条边保持水平。即使三次转角之和正好为 360 度，函数在画第一条边前已主动更改了朝向，所以返回时还要恢复原朝向。
