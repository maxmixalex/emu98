# turtle - 海龟绘图

使用海龟绘图可以编写重复执行简单动作的程序画出精细复杂的形状。

请想象绘图区有一只机器海龟位于 x-y 平面中的起始位置 (0, 0)。在 `import turtle` 之后，向它发出命令 `turtle.forward(15)`，它将朝它所面对的方向移动 15 个像素，随着它的移动画一条线段。再向它发出命令 `turtle.right(25)`，它将原地顺时针旋转 25 度。

海龟绘图是对 1967 年在 Logo 中引入的绘图工具的实现。它作为一种教育工具被创建，以即时、直观的反馈成为学习者接触编程概念的有效途径。

`turtle` 是[可选模块](python-versions.zh_CN.md)。要直接访问单个像素，参见 [casioplot](python-14-plot.zh_CN.md)。

<a id="section-1"></a>

## 教程

在 Python SHELL 中导入 `turtle` 模块的所有对象。让海龟向前走 24 步。

```pycon
>>> from turtle import *
>>> reset()
>>> forward(24)
```

你应该会看到一条由海龟绘制的线，朝向为东。改变海龟的朝向，使其向左旋转 120 度（逆时针）。

```pycon
>>> left(120)
```

让我们继续画一个三角形。

```pycon
>>> forward(24)
>>> left(120)
>>> forward(24)
```

注意海龟是如何随着你的操纵指向不同方向的。试试这些命令，也可以尝试 `backward()` 和 `right()`。许多命令还具有较短的别名，例如 [forward()](python-15-graph.zh_CN.md#api-turtle.forward) 的别名为 [fd()](python-15-graph.zh_CN.md#api-turtle.fd)。

利用循环可以更简洁地写出重复的动作。下面的程序以 90 度为转角，画出一个正方形。以下示例使用 `import turtle as t`。

```python
import turtle as t

t.reset()
for side in range(4):
    t.forward(20)
    t.left(90)
print(t.position(), t.heading())
```

正方形有四条等长的边，每个外角为 90 度。第四次转向后，海龟正好转过一周，位置和朝向都回到起始状态。下列命令的简写和全名操作同一只海龟。

<a id="section-2"></a>

## 移动和方向

<a id="api-turtle.forward"></a>

`turtle.forward(d)`

海龟前进 `d` 指定的距离，方向为海龟的朝向。移动不改变海龟的朝向。`d` 可以是小数，负值表示后退。落笔时从起点到终点画一条直线。

朝向为 `a` 度时，令 `r = a * math.pi / 180`。行进 `d` 后，横纵坐标分别增加 `d * math.cos(r)` 和 `d * math.sin(r)`。连续两次向前走同样的距离，中间向左转 180 度，位置回到起点，朝向却仍与原来相反。

<a id="api-turtle.fd"></a>

`turtle.fd(d)`

[turtle.forward](python-15-graph.zh_CN.md#api-turtle.forward) 的别名。

<a id="api-turtle.backward"></a>

`turtle.backward(d)`

让海龟沿其朝向的反方向后退 `d` 距离。海龟的朝向不会改变。等效于 `forward(-d)`。

<a id="api-turtle.back"></a>

`turtle.back(d)`

[turtle.backward](python-15-graph.zh_CN.md#api-turtle.backward) 的别名。

<a id="api-turtle.bk"></a>

`turtle.bk(d)`

[turtle.backward](python-15-graph.zh_CN.md#api-turtle.backward) 的别名。

<a id="api-turtle.goto"></a>

`turtle.goto(x, y)`

将海龟移动到绝对位置。如果画笔落下，则会画一条线。海龟的朝向不会改变。坐标分两个实参给出。已有坐标对 `p` 时用 `goto(*p)` 解包。`goto(p)` 会引发 `TypeError`。

<a id="api-turtle.setpos"></a>

`turtle.setpos(x, y)`

[turtle.goto](python-15-graph.zh_CN.md#api-turtle.goto) 的别名。

<a id="api-turtle.setposition"></a>

`turtle.setposition(x, y)`

[turtle.goto](python-15-graph.zh_CN.md#api-turtle.goto) 的别名。

<a id="api-turtle.setx"></a>

`turtle.setx(x)`

设置海龟的 x 坐标为 `x`。 y 坐标保持不变。落笔时画水平线。

从 `(3, 4)` 执行 `setx(-2)` 后，位置为 `(-2, 4)`。横向位移是 −5，落笔时留下长度为 5 的水平线段，即使此时海龟朝向正上方也是如此。

<a id="api-turtle.sety"></a>

`turtle.sety(y)`

将海龟的 y 坐标设置为 `y` 。x 坐标保持不变。落笔时画竖直线。依次调用 `setx` 与 `sety` 可画折线，直接调用 `goto` 则只画一条直线。

<a id="api-turtle.left"></a>

`turtle.left(angle)`

将海龟向左转动指定的 `angle` 度。角度可以是小数。朝向为 0 时，`left(22.5)` 得到 22.5 度。

<a id="api-turtle.lt"></a>

`turtle.lt(angle)`

[turtle.left](python-15-graph.zh_CN.md#api-turtle.left) 的别名。

<a id="api-turtle.right"></a>

`turtle.right(angle)`

将海龟向右转动指定的 `angle` 度。负角度转向相反方向。绘制正 `n` 边形时，每走完一条边，可向右转过外角 `360 / n`。

<a id="api-turtle.rt"></a>

`turtle.rt(angle)`

[turtle.right](python-15-graph.zh_CN.md#api-turtle.right) 的别名。

<a id="api-turtle.setheading"></a>

`turtle.setheading(angle)`

将海龟的朝向设置为 `angle` 度，保持当前位置不变。若原来的朝向为 30 度，`left(90)` 将使海龟朝向 120 度，`setheading(90)` 则使它朝向正上方。

| 角度 | 方向 |
| --- | --- |
| 0° | 向右 |
| 90° | 向上 |
| 180° | 向左 |
| 270° | 向下 |

<a id="api-turtle.seth"></a>

`turtle.seth(angle)`

[turtle.setheading](python-15-graph.zh_CN.md#api-turtle.setheading) 的别名。

<a id="api-turtle.circle"></a>

`turtle.circle(radius[, extent])`

绘制一个半径为 *`radius`* 的圆。圆心位于海龟左边 *`radius`* 个单位处； *`extent`* 是一个角度值，确定要绘制圆的哪个部分。如果未给出 *`extent`*，则绘制整个圆。如果 *`extent`* 不是一个完整的圆，则圆弧的一个端点是当前的画笔位置。如果 *`radius`* 为正值则按逆时针方向绘制圆弧，否则按顺时针方向绘制。最后，海龟的朝向将根据 *`extent`* 值而改变。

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

将海龟移到原点 `(0, 0)`，朝向恢复为初始的 0 度。要避免画出返回路径，先抬笔。若还需擦除图形，使用 `reset`。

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

以海龟步长单位返回从海龟到 (x,y) 的距离。在原点调用 `distance(3, 4)` 得到 5。查询不会移动海龟。

已知两端点的坐标时，可以先抬笔并用 `goto` 移到第一点，再以第二点的坐标调用 `distance`。若要沿这条线段继续前进，先用 `towards` 求出目标方向，再用 `setheading` 改变朝向。

<a id="api-turtle.towards"></a>

`turtle.towards(x, y)`

返回从海龟位置到 (x,y) 的连线的度。把结果传给 `setheading` 即可朝向目标点。距离为零时没有唯一方向，须先检查距离。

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

<a id="section-3"></a>

## 画笔与外观

<a id="api-turtle.penup"></a>

`turtle.penup()`

抬笔。海龟在移动时不绘制线条。抬笔后仍可改变位置和朝向。例如，移动到另一幅图的起点时可先抬笔。

<a id="api-turtle.pu"></a>

`turtle.pu()`

[turtle.penup](python-15-graph.zh_CN.md#api-turtle.penup) 的别名。

<a id="api-turtle.up"></a>

`turtle.up()`

[turtle.penup](python-15-graph.zh_CN.md#api-turtle.penup) 的别名。

<a id="api-turtle.pendown"></a>

`turtle.pendown()`

落笔。海龟移动时会画出一条线。初始状态为落笔。落笔不会补画此前跳过的路径。

<a id="api-turtle.pd"></a>

`turtle.pd()`

[turtle.pendown](python-15-graph.zh_CN.md#api-turtle.pendown) 的别名。

<a id="api-turtle.down"></a>

`turtle.down()`

[turtle.pendown](python-15-graph.zh_CN.md#api-turtle.pendown) 的别名。

<a id="api-turtle.isdown"></a>

`turtle.isdown()`

若画笔处于落下状态则返回 `True`，处于抬起状态则返回 `False`。绘图函数可先保存该状态，抬笔移动，在返回前恢复原状态。

<a id="api-turtle.pensize"></a>

`turtle.pensize([width])`

省略 `width` 时返回当前线宽，初始值为 1。指定宽度时修改后续笔画的线宽。允许宽度为零，若传入负数则引发 `ValueError`。

<a id="api-turtle.width"></a>

`turtle.width([width])`

[turtle.pensize](python-15-graph.zh_CN.md#api-turtle.pensize) 的别名。

<a id="api-turtle.pencolor"></a>

`turtle.pencolor()`

返回当前画笔颜色的 RGB 三元组。初始值为 `(0, 0, 0)`。该状态保存彩色分量，黑白屏幕只显示转换后的结果。

`turtle.pencolor(color)`

用颜色名或 RGB 三元组设置画笔颜色。`"white"` 对应 `(1, 1, 1)`，`"black"` 对应 `(0, 0, 0)`。

`turtle.pencolor(r, g, b)`

按红、绿、蓝顺序分别传入三个分量。分量取值范围为 0 至 1。传入 `(255, 255, 255)` 会引发 `ValueError`。这个三元组适用于 [casioplot 的颜色范围](python-14-plot.zh_CN.md#section-1)。

<a id="api-turtle.showturtle"></a>

`turtle.showturtle()`

使海龟可见。图标在当前位置出现，画笔状态不变。

<a id="api-turtle.st"></a>

`turtle.st()`

[turtle.showturtle](python-15-graph.zh_CN.md#api-turtle.showturtle) 的别名。

<a id="api-turtle.hideturtle"></a>

`turtle.hideturtle()`

使海龟变为不可见状态。如果画笔处于落下状态，移动时仍会继续绘图。

<a id="api-turtle.ht"></a>

`turtle.ht()`

[turtle.hideturtle](python-15-graph.zh_CN.md#api-turtle.hideturtle) 的别名。

<a id="api-turtle.isvisible"></a>

`turtle.isvisible()`

如果海龟可见，则返回 `True`；如果海龟被隐藏，则返回 `False`。

<a id="api-turtle.shape"></a>

`turtle.shape([name])`

返回当前形状或设置新形状。默认值为 `"classic"`。使用 `"turtle"` 切换到海龟图标。指定 `"arrow"`、`"square"` 和 `"circle"` 等名称引发 `ValueError`。

<a id="api-turtle.speed"></a>

`turtle.speed([speed])`

返回当前速度或设置后续命令的速度。初始值为 5。若希望直接显示结果，使用 `speed(0)` 跳过中间移动过程。将速度设为 11 或 −1 后，查询结果为 0。

<a id="api-turtle.write"></a>

`turtle.write(text)`

在当前位置写入标注。实参可以是字符串或数值。若要控制小数位数，可先用 `"{:.2f}".format(x)` 生成标签。只能传入一个实参。

<a id="api-turtle.clear"></a>

`turtle.clear()`

从屏幕上删除海龟的绘图。海龟的位置和朝向不受影响。

<a id="api-turtle.reset"></a>

`turtle.reset()`

删除海龟的绘图，并将海龟重新居中。海龟的设置将恢复为默认值。

| 操作 | 已画的图形 | 位置和朝向 |
| --- | --- | --- |
| `clear()` | 擦除 | 保持不变 |
| `home()` | 保留，落笔时另画返回路径 | 返回原点，朝右 |
| `reset()` | 擦除 | 返回原点，朝右 |

<a id="section-4"></a>

## 示例 - 绘制不连续的路径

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
