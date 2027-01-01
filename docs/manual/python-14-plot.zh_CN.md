# casioplot - 像素绘图

`casioplot` 提供对绘图缓冲区的逐点读写和文本绘制。缓冲区保存一幅图。绘图操作会立即改变它的内容，调用 [show_screen()](python-14-plot.zh_CN.md#api-casioplot.show_screen) 后，屏幕才显示修改后的图像。

下面的例子从左下角开始画一条对角线。横坐标每增加 1，纵坐标就减少 1。最后一个点是 `(63, 0)`。

```python
import casioplot as cp

cp.clear_screen()
for x in range(64):
    cp.set_pixel(x, 63 - x)
print(cp.get_pixel(0, 63))  # (0, 0, 0)
cp.show_screen()
```

<a id="section-1"></a>

## 坐标与颜色

黑白机型的绘图区为 128 × 64 像素。左上角为 `(0, 0)`，右下角为 `(127, 63)`。整数横坐标向右增加，纵坐标向下增加。例如，从 `(20, 12)` 向右移动 3 个像素，再向上移动 5 个像素，所得坐标是 `(23, 7)`。遍历整行可用 `range(128)`，遍历整列可用 `range(64)`。

如果已知矩形左上角 `(x, y)` 及像素宽高 w、h，其右下角是 `(x + w - 1, y + h - 1)`。宽高为正时，矩形完整落入屏幕的条件是 `0 <= x`、`x + w <= 128`、`0 <= y` 和 `y + h <= 64`。

颜色由含三个整数的元组或列表指定，分量顺序为红、绿、蓝，范围为 0 至 255。红、绿、蓝分量分别至少为 248、252、248 时得到白色，其余为黑色。省略颜色时使用黑色。

| 写入颜色 | 屏幕效果 | `get_pixel` 读数 |
| --- | --- | --- |
| `(0, 0, 0)` | 黑 | `(0, 0, 0)` |
| `(255, 0, 0)` | 黑 | `(0, 0, 0)` |
| `(248, 251, 248)` | 黑 | `(0, 0, 0)` |
| `(248, 252, 248)` | 白 | `(255, 255, 255)` |

若要擦除单个点，写入 `(255, 255, 255)`。`get_pixel` 返回黑白转换后的颜色，因此无法从返回值还原传入的彩色分量。

逐个处理像素之前，可用左闭右开区间计算矩形的可见部分。若横向范围为 `[x, x + w)`，可见列从 `max(0, x)` 开始，到 `min(128, x + w)` 之前结束。纵向用 64 做相同计算。只要有一个区间为空，可见面积就是零。

```python
def visible(x, y, w, h):
    left = max(0, x)
    top = max(0, y)
    right = min(128, x + w)
    bottom = min(64, y + h)
    return max(0, right - left) * max(0, bottom - top)

print(visible(120, 60, 12, 6))  # 32
print(visible(-2, -2, 4, 4))    # 4
print(visible(128, 0, 5, 5))    # 0
```

第二个矩形只覆盖最左两列、最上两行。第三个矩形的左边界刚好在屏幕之外。这个计算统计位置，与颜色无关。若在白底上画两个互相覆盖的实心黑色图形，画完后统计黑像素得到的是两者并集的面积。

<a id="section-2"></a>

## 绘图函数

<a id="api-casioplot.clear_screen"></a>

`casioplot.clear_screen()`

将整个缓冲区置为白色。返回 `None`。开始绘制新图时调用一次。若放在逐点绘制的循环内，每次循环都会抹掉先前的结果。

绘制同一幅图的不同部分时，可把清除和显示都留给调用者，使各个绘图函数只叠加自己的内容。例如先画坐标轴、再画曲线、最后写标签，三者都保留在同一缓冲区中。

<a id="api-casioplot.set_pixel"></a>

`casioplot.set_pixel(x, y[, color])`

将指定颜色写入坐标 (x, y)。忽略绘图区以外的坐标。返回 `None`。同一点多次写入时，以最后一次写入为准。坐标为整数。若计算得到的是非负浮点数，可用 `int(x + 0.5)` 舍入到最近一列，恰在两列中间时取右边一列。

浮点坐标、缺少分量的颜色或颜色名引发 `TypeError`。例如 `cp.set_pixel(1.0, 2)` 中的 `1.0` 即使没有小数部分，仍是浮点数。

<a id="api-casioplot.get_pixel"></a>

`casioplot.get_pixel(x, y)`

返回该点当前颜色的 RGB 元组。黑色为 `(0, 0, 0)`，白色为 `(255, 255, 255)`。越界返回 `None`。无需先显示缓冲区。判断一点是否为黑色时，应将返回值与黑色元组比较。两个 RGB 元组都是非空元组，在条件表达式中都为真。

```python
import casioplot as cp

cp.clear_screen()
print(cp.get_pixel(127, 63))  # (255, 255, 255)
cp.set_pixel(127, 63)
print(cp.get_pixel(127, 63))  # (0, 0, 0)
cp.set_pixel(128, 63)
print(cp.get_pixel(128, 63))  # None
```

<a id="api-casioplot.draw_string"></a>

`casioplot.draw_string(x, y, text[, color[, size]])`

从指定位置绘制可显示的 ASCII 文本。`size` 可取 `"small"`、`"medium"`（默认）或 `"large"`。超出绘图区的部分被裁切。返回 `None`。

按位置指定字号时，须先给出颜色。`cp.draw_string(2, 4, "Area", "large")` 将 `"large"` 放在颜色参数的位置。要绘制大号黑字，第四个参数传 `(0, 0, 0)`，第五个参数再传 `"large"`。若要显示数值，先用 `str(n)` 转为文本。

字号名称区分大小写。无法识别的名称会引发 `ValueError`。`text` 必须是字符串，直接传入数值会引发 `TypeError`。例如，显示两位小数可用 `draw_string(0, 0, "{:.2f}".format(x))`。

<a id="api-casioplot.show_screen"></a>

`casioplot.show_screen()`

显示缓冲区。将多次写入合并到一次显示可以避免逐点刷新。返回 `None`。下例先清空缓冲区，再写入文字，最后显示。

```python
import casioplot as cp

cp.clear_screen()
cp.draw_string(2, 4, "Area", (0, 0, 0), "large")
cp.show_screen()
```

<a id="section-3"></a>

## 示例 - 矩形的可见面积

以下程序在屏幕右下角绘制宽 12、高 6 的实心矩形。程序随后遍历原矩形的所有位置，统计实际写入的黑点数。

```python
import casioplot as cp

def box(x, y, w, h):
    for row in range(y, y + h):
        for col in range(x, x + w):
            cp.set_pixel(col, row)

cp.clear_screen()
box(120, 60, 12, 6)
n = 0
for y in range(60, 66):
    for x in range(120, 132):
        if cp.get_pixel(x, y) == (0, 0, 0):
            n += 1
cp.draw_string(2, 2, "Pixels: " + str(n))
cp.show_screen()
```

屏幕上显示 `Pixels: 32`。第 120 至 127 列有 8 列，第 60 至 63 行有 4 行，共 32 个可见像素。把横坐标 120 改为 116、纵坐标 60 改为 58，并相应调整统计循环的范围，可显示全部 72 个像素。

对相互覆盖的矩形，逐个求可见面积再相加会重复计算交集。若两块都涂成黑色，缓冲区已经给出了并集。对包含两者的最小矩形只遍历一次，统计其中的黑点，便可求出实际涂黑的像素数。若先前还画了坐标轴，则统计也包括轴上的黑点，除非在计算面积之后才画轴。

**绘制点阵字符**

每个整数表示一行，低五位分别对应五列。起点 `(x, y)` 给出字形外接矩形的左上角。只写值为 1 的像素，值为 0 的位置保留原有内容。这种字模可以覆盖在坐标轴上而不擦掉轴线。

```python
import casioplot as cp

def glyph(x, y, rows):
    for row in rows:
        for i in range(5):
            if row & (16 >> i):
                cp.set_pixel(x + i, y)
        y += 1

cp.clear_screen()
a = [14, 17, 17, 31, 17, 17, 17]
glyph(2, 2, a)
glyph(8, 2, a)
cp.show_screen()
```

每行从最高的有效位开始读取。第 1 行的 `14` 为二进制 `01110`，点亮中间三列。第 4 行的 `31` 为 `11111`，横跨全部五列。第二个字符与第一个相隔一列。

<a id="section-4"></a>

## 常见问题

**曲线为何上下颠倒？**　数学坐标的纵轴通常向上。若纵坐标已换算为从底部开始的像素数 y，应传入行号 `63 - y`。任意坐标范围的换算方法见[把函数图像映射到像素](python-transform.zh_CN.md)。

**为什么读得到黑点，屏幕却没有变化？**　`get_pixel` 读取绘图缓冲区。检查最后一次写入之后是否调用了 `show_screen()`，以及两次调用之间是否又清空了缓冲区。

**为什么黑色文字没有显示？**　检查起点是否位于绘图区内，文字所在位置是否已有黑色图案。若背景为黑色，可将文字颜色指定为白色。

参见[海龟绘图](python-15-graph.zh_CN.md)和[统计绘图](python-15-pyplot.zh_CN.md)。
