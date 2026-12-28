# casioplot — 像素绘图

[CASIO Python](python.zh_CN.md) » casioplot — 像素绘图　|　[上一页](python-13-random.zh_CN.md)　|　[下一页](python-15-graph.zh_CN.md)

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

黑白机型的绘图区为 128 × 64 像素。左上角为 `(0, 0)`，右下角为 `(127, 63)`。整数横坐标向右增加，纵坐标向下增加。

颜色由含三个整数的元组或列表指定，分量顺序为红、绿、蓝，范围为 0 至 255。红、绿、蓝分量分别至少为 248、252、248 时得到白色，其余为黑色。省略颜色时使用黑色。

## 绘图函数

`casioplot.clear_screen()`

将整个缓冲区置为白色。返回 `None`。

`casioplot.set_pixel(x, y[, color])`

将指定颜色写入坐标 (x, y)。忽略绘图区以外的坐标。返回 `None`。

`casioplot.get_pixel(x, y)`

返回该点当前颜色的 RGB 元组。黑色为 `(0, 0, 0)`，白色为 `(255, 255, 255)`。越界返回 `None`。无需先显示缓冲区。

`casioplot.draw_string(x, y, text[, color[, size]])`

从指定位置绘制可显示的 ASCII 文本。size 为 `"medium"`（默认）或 `"large"`。超出绘图区的部分被裁切。

`casioplot.show_screen()`

显示缓冲区。将多次写入合并到一次显示可以避免逐点刷新。

```python
import casioplot as cp

cp.clear_screen()
cp.draw_string(2, 4, "Area", (0, 0, 0), "large")
cp.show_screen()
```

**参见**　Graph 35+E II 另有 [turtle](python-15-graph.zh_CN.md) 和 [matplotlib.pyplot](python-15-pyplot.zh_CN.md) 两个绘图模块。

[CASIO Python](python.zh_CN.md) » casioplot — 像素绘图　|　[上一页](python-13-random.zh_CN.md)　|　[下一页](python-15-graph.zh_CN.md)
