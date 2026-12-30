# 13. 在屏幕上绘图

要把数据画到屏幕指定的位置，可以用 [casioplot](python-14-plot.zh_CN.md) 直接访问像素。提供 [turtle](python-15-graph.zh_CN.md) 的机型还可以按照前进的距离和转向的角度绘图。

<a id="section-1"></a>

## 13.1. 绘图缓冲区

`casioplot` 使用屏幕像素坐标。黑白屏有 128 列、64 行，左上角为 `(0, 0)`，右下角为 `(127, 63)`。横坐标向右增大，纵坐标向下增大。数据坐标若按通常的数学约定向上增大，绘制时应反转纵轴的方向。

`clear_screen` 清空绘图缓冲区，`set_pixel` 修改指定位置的像素，`show_screen` 显示缓冲区的内容。把显示操作放在循环之外，可以在完成整幅图后一次显示。按 [[key:EXIT]] 从绘图画面返回 SHELL。

```python
import casioplot as cp

cp.clear_screen()
for x in range(64):
    cp.set_pixel(x, x)
    cp.set_pixel(127 - x, x)
cp.show_screen()
```

两个点在同一行上关于屏幕的中线对称。由于列号从 0 开始，列 `x` 关于中线的对称位置为 `127 - x`。两条斜线在最下面一行分别到达第 63 和 64 列。

<a id="section-2"></a>

## 13.2. 选择比例尺

将四个计时读数与 1 000 毫秒的基准比较。用第 32 行作为基线，每行代表 2 毫秒。先求读数相对基准的偏移量，再从基线的行号中减去这个偏移量。

```python
import casioplot as cp

values = [1010, 945, 1020, 970]
cp.clear_screen()
for x in range(0, 128, 4):
    cp.set_pixel(x, 32)
for i in range(len(values)):
    x = 16 + 30 * i
    y = 32 - (values[i] - 1000) // 2
    for dx in [-1, 0, 1]:
        cp.set_pixel(x + dx, y)
cp.show_screen()
```

| 读数（毫秒） | 横坐标 | 偏移量 | 像素行 |
|，|，|，|，|
| 1010 | 16 | 5 | 27 |
| 945 | 46 | −28 | 60 |
| 1020 | 76 | 10 | 22 |
| 970 | 106 | −15 | 47 |

`//` 向下取整，故 `-55 // 2` 为 `-28`。读数 944 和 945 映射到同一行。改变比例尺时，从原始读数重新计算行号可以避免重复量化。

<a id="section-3"></a>

## 13.3. 裁剪与边界

把第二项改为 900 后，计算得到的行号为 82，超出屏幕下边界。`set_pixel` 忽略越界写入。将比例改为每行 4 毫秒，标记就会出现在第 57 行。三像素宽的水平标记若要完整显示，其中心必须落在第 1 至 126 列。参阅[坐标变换](python-transform.zh_CN.md)。

在 `show_screen` 之前也可以用 [get_pixel](python-14-plot.zh_CN.md#api-casioplot.get_pixel) 读取缓冲区。上例中的 `cp.get_pixel(16, 27)` 返回黑色 `(0, 0, 0)`，`cp.get_pixel(16, 28)` 返回白色 `(255, 255, 255)`。坐标越界时返回 `None`。

<a id="section-4"></a>

## 13.4. 标注与间距

`draw_string` 在指定位置绘制字符串。以下布局将第 0 至 15 行留给标题，第 16 至 63 行作为绘图区。横向两端各留一列，用于显示最外侧标记的边缘。

```python
import casioplot as cp

values = [1010, 900, 1020, 970, 1000]
n = len(values)
cp.clear_screen()
cp.draw_string(0, 0, "n={}".format(n))
for i in range(n):
    if n == 1:
        x = 64
    else:
        x = 1 + 125 * i // (n - 1)
    y = 40 - (values[i] - 1000) // 5
    if 16 <= y < 64:
        for dx in [-1, 0, 1]:
            cp.set_pixel(x + dx, y)
cp.show_screen()
```

五个标记的中心依次在第 1、32、63、94 和 126 列。首尾相隔 125 列，分成四段，每段的理想宽度为 31.25。先乘后除可将取整误差分散到各段。若先算 `125 // 4` 再乘 `i`，最后一个中心只能到第 125 列。仅有一项时，单独处理 `n == 1`，避免除以零。

<a id="section-5"></a>

## 13.5. 海龟绘图

使用海龟绘图可以编写重复执行简单动作的程序画出精细复杂的形状。

请想象绘图区有一只机器海龟位于 x-y 平面中的起始位置 (0, 0)。 在 `import turtle` 之后，向它发出命令 `turtle.forward(15)`，它将（在屏幕上！）朝它所面对的方向移动 15 个像素，随着它的移动画一条线段。 再向它发出命令 `turtle.right(25)`，它将原地顺时针旋转 25 度。

在 Python shell 中，导入 `turtle` 模块的所有对象：

```pycon
>>> from turtle import *
```

要在计算器的屏幕上画一个三角形，先让海龟前进 30 步。

```pycon
>>> forward(30)
```

你应该会看到一条由海龟绘制的线，朝向为东。改变海龟的朝向，使其向左旋转 120 度（逆时针）:

```pycon
>>> left(120)
```

让我们继续画一个三角形：

```pycon
>>> forward(30)
>>> left(120)
>>> forward(30)
```

尝试使用这些命令，也可以尝试 `backward()` 和 `right()`。许多命令还具有较短的别名，例如 [`forward()`](python-15-graph.zh_CN.md#api-turtle.forward) 的别名为 `fd()`。

<a id="section-6"></a>

## 13.6. 画笔控制

您也可以在不绘制线条的情况下移动海龟，即在移动前抬起画笔: `up()`。 要重新开始绘制，请使用 `down()`。

```python
from turtle import *

reset()
up()
goto(-15, -10)
down()
for side in range(3):
    forward(30)
    left(120)
```

使用循环，可以构建出各种几何图案：

```python
from turtle import *

reset()
for steps in range(1, 24):
    forward(steps)
    right(30)
```

第一个循环的每条边等长，三次转向后海龟回到出发点。第二个循环每次前进的距离增加一个单位。海龟每走十二段便转过一周，轨迹逐渐向外展开。
