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

| 分类 | 条目 |
| --- | --- |
| 移动和方向 | [forward](python-15-graph.zh_CN.md#api-turtle.forward) · [fd](python-15-graph.zh_CN.md#api-turtle.fd) · [backward](python-15-graph.zh_CN.md#api-turtle.backward) · [back](python-15-graph.zh_CN.md#api-turtle.back) · [bk](python-15-graph.zh_CN.md#api-turtle.bk) · [goto](python-15-graph.zh_CN.md#api-turtle.goto) · [setpos](python-15-graph.zh_CN.md#api-turtle.setpos) · [setposition](python-15-graph.zh_CN.md#api-turtle.setposition) · [setx](python-15-graph.zh_CN.md#api-turtle.setx) · [sety](python-15-graph.zh_CN.md#api-turtle.sety) · [left](python-15-graph.zh_CN.md#api-turtle.left) · [lt](python-15-graph.zh_CN.md#api-turtle.lt) · [right](python-15-graph.zh_CN.md#api-turtle.right) · [rt](python-15-graph.zh_CN.md#api-turtle.rt) · [setheading](python-15-graph.zh_CN.md#api-turtle.setheading) · [seth](python-15-graph.zh_CN.md#api-turtle.seth) · [circle](python-15-graph.zh_CN.md#api-turtle.circle) · [home](python-15-graph.zh_CN.md#api-turtle.home) · [position](python-15-graph.zh_CN.md#api-turtle.position) · [pos](python-15-graph.zh_CN.md#api-turtle.pos) · [xcor](python-15-graph.zh_CN.md#api-turtle.xcor) · [ycor](python-15-graph.zh_CN.md#api-turtle.ycor) · [heading](python-15-graph.zh_CN.md#api-turtle.heading) · [distance](python-15-graph.zh_CN.md#api-turtle.distance) · [towards](python-15-graph.zh_CN.md#api-turtle.towards) |
| 画笔与外观 | [penup](python-15-graph.zh_CN.md#api-turtle.penup) · [pu](python-15-graph.zh_CN.md#api-turtle.pu) · [up](python-15-graph.zh_CN.md#api-turtle.up) · [pendown](python-15-graph.zh_CN.md#api-turtle.pendown) · [pd](python-15-graph.zh_CN.md#api-turtle.pd) · [down](python-15-graph.zh_CN.md#api-turtle.down) · [isdown](python-15-graph.zh_CN.md#api-turtle.isdown) · [pensize](python-15-graph.zh_CN.md#api-turtle.pensize) · [width](python-15-graph.zh_CN.md#api-turtle.width) · [pencolor](python-15-graph.zh_CN.md#api-turtle.pencolor) · [showturtle](python-15-graph.zh_CN.md#api-turtle.showturtle) · [st](python-15-graph.zh_CN.md#api-turtle.st) · [hideturtle](python-15-graph.zh_CN.md#api-turtle.hideturtle) · [ht](python-15-graph.zh_CN.md#api-turtle.ht) · [isvisible](python-15-graph.zh_CN.md#api-turtle.isvisible) · [shape](python-15-graph.zh_CN.md#api-turtle.shape) · [speed](python-15-graph.zh_CN.md#api-turtle.speed) · [write](python-15-graph.zh_CN.md#api-turtle.write) · [clear](python-15-graph.zh_CN.md#api-turtle.clear) · [reset](python-15-graph.zh_CN.md#api-turtle.reset) |

<a id="section-1"></a>

## 移动和方向

<a id="api-turtle.forward"></a>

`turtle.forward(d)`

沿当前朝向移动 `d` 个单位。`d` 允许小数，负值表示后退。操作保持朝向，落笔时画出从起点到终点的直线段。

朝向为 `a` 度时，令 `r = a * math.pi / 180`。行进 `d` 后，横纵坐标分别增加 `d * math.cos(r)` 和 `d * math.sin(r)`。连续两次向前走同样的距离，中间向左转 180 度，位置回到起点，朝向却仍与原来相反。

<a id="api-turtle.fd"></a>

`turtle.fd(d)`

[turtle.forward](python-15-graph.zh_CN.md#api-turtle.forward) 的别名。

<a id="api-turtle.backward"></a>

`turtle.backward(d)`

沿当前朝向的反方向移动 `d` 个单位。等效于 `forward(-d)`。海龟不会转身，后续的 `forward` 仍朝原方向前进。

<a id="api-turtle.back"></a>

`turtle.back(d)`

[turtle.backward](python-15-graph.zh_CN.md#api-turtle.backward) 的别名。

<a id="api-turtle.bk"></a>

`turtle.bk(d)`

[turtle.backward](python-15-graph.zh_CN.md#api-turtle.backward) 的别名。

<a id="api-turtle.goto"></a>

`turtle.goto(x, y)`

直线移动到绝对坐标 `(x, y)`，保留当前朝向。坐标分两个实参给出。已有坐标对 `p` 时用 `goto(*p)` 解包。OS 3.50 上的 `goto(p)` 会引发 `TypeError`。

<a id="api-turtle.setpos"></a>

`turtle.setpos(x, y)`

[turtle.goto](python-15-graph.zh_CN.md#api-turtle.goto) 的别名。

<a id="api-turtle.setposition"></a>

`turtle.setposition(x, y)`

[turtle.goto](python-15-graph.zh_CN.md#api-turtle.goto) 的别名。

<a id="api-turtle.setx"></a>

`turtle.setx(x)`

将横坐标设为 `x`，纵坐标和朝向不变。落笔时画水平线。

从 `(3, 4)` 执行 `setx(-2)` 后，位置为 `(-2, 4)`。横向位移是 −5，落笔时留下长度为 5 的水平线段，即使此时海龟朝向正上方也是如此。

<a id="api-turtle.sety"></a>

`turtle.sety(y)`

将纵坐标设为 `y`，横坐标和朝向不变。落笔时画竖直线。依次调用 `setx` 与 `sety` 可画折线，直接调用 `goto` 则只画一条直线。

<a id="api-turtle.left"></a>

`turtle.left(angle)`

原地逆时针转动 `angle` 度。角度可以是小数。朝向为 0 时，`left(22.5)` 得到 22.5 度。

<a id="api-turtle.lt"></a>

`turtle.lt(angle)`

[turtle.left](python-15-graph.zh_CN.md#api-turtle.left) 的别名。

<a id="api-turtle.right"></a>

`turtle.right(angle)`

原地顺时针转动 `angle` 度。负角度转向相反方向。绘制正 `n` 边形时，每走完一条边，可向右转过外角 `360 / n`。

<a id="api-turtle.rt"></a>

`turtle.rt(angle)`

[turtle.right](python-15-graph.zh_CN.md#api-turtle.right) 的别名。

<a id="api-turtle.setheading"></a>

`turtle.setheading(angle)`

设置绝对朝向。朝向为 30 度时，`left(90)` 得到 120 度，而 `setheading(90)` 得到 90 度。两者都保留当前位置。

<a id="api-turtle.seth"></a>

`turtle.seth(angle)`

[turtle.setheading](python-15-graph.zh_CN.md#api-turtle.setheading) 的别名。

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

以二元组 `(x, y)` 返回当前位置。该坐标对可以保存起来，随后用 `goto(*p)` 恢复位置。若还要恢复朝向，须另存 `heading()` 的结果。

<a id="api-turtle.pos"></a>

`turtle.pos()`

[turtle.position](python-15-graph.zh_CN.md#api-turtle.position) 的别名。

<a id="api-turtle.xcor"></a>

`turtle.xcor()`

返回当前横坐标，等价于 `position()[0]`。

<a id="api-turtle.ycor"></a>

`turtle.ycor()`

返回当前纵坐标，等价于 `position()[1]`。

<a id="api-turtle.heading"></a>

`turtle.heading()`

返回以度为单位的朝向。从初始朝向执行 `left(90)` 和 `forward(5)` 后，纵坐标增加 5。此方向与像素缓冲区行号的增长方向相反。

<a id="api-turtle.distance"></a>

`turtle.distance(x, y)`

返回当前位置到指定点的直线距离。在原点调用 `distance(3, 4)` 得到 5。查询不会移动海龟。

已知两端点的坐标时，可以先抬笔并用 `goto` 移到第一点，再以第二点的坐标调用 `distance`。若要沿这条线段继续前进，先用 `towards` 求出目标方向，再用 `setheading` 改变朝向。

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

抬起画笔。移动仍会改变位置，沿圆弧移动仍可改变朝向，但不会画出连接线。需要移动到另一幅图的起点时可先调用此函数。

<a id="api-turtle.pu"></a>

`turtle.pu()`

[turtle.penup](python-15-graph.zh_CN.md#api-turtle.penup) 的别名。

<a id="api-turtle.up"></a>

`turtle.up()`

[turtle.penup](python-15-graph.zh_CN.md#api-turtle.penup) 的别名。

<a id="api-turtle.pendown"></a>

`turtle.pendown()`

落下画笔，后续移动会留下线条。初始状态为落笔。落笔不会补画此前跳过的路径。

<a id="api-turtle.pd"></a>

`turtle.pd()`

[turtle.pendown](python-15-graph.zh_CN.md#api-turtle.pendown) 的别名。

<a id="api-turtle.down"></a>

`turtle.down()`

[turtle.pendown](python-15-graph.zh_CN.md#api-turtle.pendown) 的别名。

<a id="api-turtle.isdown"></a>

`turtle.isdown()`

落笔时返回 `True`。绘图函数可先保存该状态，抬笔移动，在返回前恢复原状态。

<a id="api-turtle.pensize"></a>

`turtle.pensize([width])`

省略 `width` 时返回当前线宽，初始值为 1。指定宽度时修改后续笔画的线宽。OS 3.50 允许宽度为零，若传入负数则引发 `ValueError`。

<a id="api-turtle.width"></a>

`turtle.width([width])`

[turtle.pensize](python-15-graph.zh_CN.md#api-turtle.pensize) 的别名。

<a id="api-turtle.pencolor"></a>

`turtle.pencolor()`

返回当前画笔颜色的 RGB 三元组。初始值为 `(0, 0, 0)`。该状态保存彩色分量，黑白屏幕只显示转换后的结果。

`turtle.pencolor(color)`

用颜色名或 RGB 三元组设置画笔颜色。`"white"` 对应 `(1, 1, 1)`，`"black"` 对应 `(0, 0, 0)`。

`turtle.pencolor(r, g, b)`

按红、绿、蓝顺序分别传入三个分量。分量取值范围为 0 至 1。OS 3.50 上传入 `(255, 255, 255)` 会引发 `ValueError`。这个三元组适用于 [casioplot 的颜色范围](python-14-plot.zh_CN.md#section-1)。

<a id="api-turtle.showturtle"></a>

`turtle.showturtle()`

显示海龟图标。图标在当前位置出现，画笔状态不变。

<a id="api-turtle.st"></a>

`turtle.st()`

[turtle.showturtle](python-15-graph.zh_CN.md#api-turtle.showturtle) 的别名。

<a id="api-turtle.hideturtle"></a>

`turtle.hideturtle()`

隐藏海龟图标以露出线条的端点。图标隐藏后仍能移动和绘图。

<a id="api-turtle.ht"></a>

`turtle.ht()`

[turtle.hideturtle](python-15-graph.zh_CN.md#api-turtle.hideturtle) 的别名。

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

在当前位置写入标注。实参可以是字符串或数值。若要控制小数位数，可先用 `"{:.2f}".format(x)` 生成标签。OS 3.50 上只能传入一个实参。

<a id="api-turtle.clear"></a>

`turtle.clear()`

擦除图形，保留当前位置和朝向。新图可以从前一幅图的终点开始。

`clear`、`home` 和 `reset` 适用于不同操作。`clear` 保留绘图者的位置，`home` 保留已绘制的图案，`reset` 擦除图案并恢复初始位置与朝向。若只想从原点再画一遍已有路径，可抬笔、回到原点、落笔，最后执行原来的移动命令。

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
