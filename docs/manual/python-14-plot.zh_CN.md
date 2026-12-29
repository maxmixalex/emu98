# 像素绘图 casioplot

[CASIO Python](python.zh_CN.md) » [库参考](python-library.zh_CN.md) » [图形与显示](python-graphics.zh_CN.md) » 像素绘图 casioplot  |  [上一页](python-graphics.zh_CN.md)  |  [下一页](python-15-graph.zh_CN.md)

`casioplot` 在内存中的绘图缓冲区上操作。绘图函数立即更新缓冲区，调用 `show_screen()` 才将结果显示在屏幕上。

```python
import casioplot as cp

cp.clear_screen()
for x in range(64):
    cp.set_pixel(x, 63 - x)
print(cp.get_pixel(0, 63))  # (0, 0, 0)
cp.show_screen()
```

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

## 绘图函数

`casioplot.clear_screen()`

将整个缓冲区置为白色。返回 `None`。开始绘制新图时调用一次。若放在逐点绘制的循环内，每次循环都会抹掉先前的结果。

`casioplot.set_pixel(x, y[, color])`

将指定颜色写入坐标 (x, y)。忽略绘图区以外的坐标。返回 `None`。同一点多次写入时，以最后一次写入为准。坐标为整数。若计算得到的是非负浮点数，可用 `int(x + 0.5)` 舍入到最近一列，恰在两列中间时取右边一列。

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

`casioplot.draw_string(x, y, text[, color[, size]])`

从指定位置绘制可显示的 ASCII 文本。size 为 `"medium"`（默认）或 `"large"`。超出绘图区的部分被裁切。返回 `None`。

按位置指定字号时，须先给出颜色。`cp.draw_string(2, 4, "Area", "large")` 将 `"large"` 放在颜色参数的位置。要绘制大号黑字，第四个参数传 `(0, 0, 0)`，第五个参数再传 `"large"`。若要显示数值，先用 `str(n)` 转为文本。

`casioplot.show_screen()`

显示缓冲区。将多次写入合并到一次显示可以避免逐点刷新。返回 `None`。下例先清空缓冲区，再写入文字，最后显示。

```python
import casioplot as cp

cp.clear_screen()
cp.draw_string(2, 4, "Area", (0, 0, 0), "large")
cp.show_screen()
```

## 绘制矩形并检查裁切结果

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

## 常见问题

**曲线为何上下颠倒？**　数学坐标的纵轴通常向上。若纵坐标已换算为从底部开始的像素数 y，应传入行号 `63 - y`。任意坐标范围的换算方法见[把函数图像映射到像素](python-transform.zh_CN.md)。

**为什么读得到黑点，屏幕却没有变化？**　`get_pixel` 读取绘图缓冲区。检查最后一次写入之后是否调用了 `show_screen()`，以及两次调用之间是否又清空了缓冲区。

**为什么黑色文字没有显示？**　检查起点是否位于绘图区内，文字所在位置是否已有黑色图案。若背景为黑色，可将文字颜色指定为白色。

**参见**　Graph 35+E II 另有 [turtle](python-15-graph.zh_CN.md) 和 [matplotlib.pyplot](python-15-pyplot.zh_CN.md) 两个绘图模块。
