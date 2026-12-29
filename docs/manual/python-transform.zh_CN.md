# 把函数图像映射到像素

[CASIO Python](python.zh_CN.md) » [专题指南](python-howto.zh_CN.md) » 把函数图像映射到像素  |  [上一页](python-sample.zh_CN.md)  |  [下一页](python-memory.zh_CN.md)

## 端点和原点

记绘图区的左右边界为 `xmin`、`xmax`，上下边界为 `ymax`、`ymin`。列坐标为 0 至 127，共 128 个采样点，区间之间只有 127 段。第 0 列取 `xmin`，第 127 列取 `xmax`。纵坐标由顶端向下增加，第 0 行对应 `ymax`。

```text
x   = xmin + column * (xmax - xmin) / 127
row = (ymax - y) * 63 / (ymax - ymin)
```

## 绘制一个周期

```python
import math
import casioplot as cp

xmin, xmax = -math.pi, math.pi
ymin, ymax = -1, 1
cp.clear_screen()
for col in range(128):
    x = xmin + col * (xmax - xmin) / 127
    y = math.sin(x)
    if ymin <= y <= ymax:
        row = (ymax - y) * 63 / (ymax - ymin)
        cp.set_pixel(col, int(row + 0.5))
cp.show_screen()
```

用于取整的行号已由范围检查保证非负。加入 0.5 再截断可将非负数舍入到最近的像素，在正好相距半个像素时选较大的行号。左右边界处的曲线应落在中间两行之一。

## 裁切和采样

把纵轴范围改成 `[-0.5, 0.5]`，波峰和波谷应留下空白。若把所有超出范围的值强制设成边界值，图中会出现并不存在的水平线。对不连续的函数，分母为零时应跳过该点。如果还要连接相邻样本，应同时切断前一段折线。

一列一个样本可能遗漏狭窄的特征。可先缩小横轴区间再重绘，比较两次结果。显示缩放只放大已有像素，不会增加函数的采样点。
