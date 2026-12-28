# 14. casioplot 模块

## 坐标和颜色

本页采用黑白 GIII 机型的 128 × 64 绘图区。先执行 `import casioplot as cp`。原点在左上角。x 向右递增，y 向下递增。

| 参数 | 接受的值 |
| --- | --- |
| x、y | 整数。x 为 0 至 127，y 为 0 至 63。 |
| color | 三个 0 至 255 的整数组成的 RGB 元组或列表，默认黑色。 |
| text | 由可显示的 ASCII 字符组成的字符串 |
| size | `"medium"`（默认）或 `"large"` |

红、绿、蓝分量分别达到 248、252、248 时显示白色，其他颜色显示黑色。推荐直接传入 `(0, 0, 0)` 或 `(255, 255, 255)`。

## 绘图函数

下列方括号表示可选参数。绘图先写入缓冲区，最后调用 show_screen 显示。

| 调用 | 效果与返回值 |
| --- | --- |
| `cp.clear_screen()` | 将绘图缓冲区清为白色 |
| `cp.set_pixel(x, y[, color])` | 写入一点，坐标越界时忽略 |
| `cp.get_pixel(x, y)` | 返回黑或白的 RGB 元组，越界返回 None |
| `cp.draw_string(x, y, text[, color[, size]])` | 从指定位置绘制，超出边界部分被裁切 |
| `cp.show_screen()` | 显示绘图缓冲区 |

```python
import casioplot as cp
cp.clear_screen()
for x in range(40):
    cp.set_pixel(x, x)
cp.draw_string(45, 10, "Line")
cp.show_screen()
```

本例从 (0, 0) 到 (39, 39) 画出一条对角线，并在右侧标注 Line。

[目录](python.zh_CN.md)　[‹ math 与 random 模块](python-13-math.zh_CN.md)　[Graph 35+E II 扩展绘图库 ›](python-15-graph.zh_CN.md)
