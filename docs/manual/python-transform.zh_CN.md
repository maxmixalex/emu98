# 把函数图像映射到像素

<a id="section-1"></a>

## 端点和原点

记绘图区的左右边界为 `xmin`、`xmax`，上下边界为 `ymax`、`ymin`。列坐标为 0 至 127，共 128 个采样点，区间之间只有 127 段。第 0 列取 `xmin`，第 127 列取 `xmax`。纵坐标由顶端向下增加，第 0 行对应 `ymax`。

```text
x   = xmin + column * (xmax - xmin) / 127
row = (ymax - y) * 63 / (ymax - ymin)
```

分母使用 127，因为两端像素均参与采样。反向查找某个已知值在屏幕上的位置时，用 `column = (x - xmin) * 127 / (xmax - xmin)`。横纵坐标范围都必须有正的跨度。纵向变换的逆公式可求出一行中心所代表的数值。

```text
y = ymax - row * (ymax - ymin) / 63
```

在区间 `[-1, 1]` 上，纵向一个像素对应 `2 / 63`。中间的第 31 和 32 行分别代表 `1 / 63` 和 `-1 / 63`，没有一行恰好对应零。采用就近舍入时，从显示位置反推数值，舍入误差最多为半行。

<a id="section-2"></a>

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

曲线最低点在第 32 列附近，最高点在第 95 列附近。中间的两次采样分处零点两侧。横坐标从 −π 增大到 −π/2 的过程中，正弦值从 0 降至 −1，行号因而从 32 附近增至 63。

<a id="section-3"></a>

## 裁切和采样

把纵轴范围改成 `[-0.5, 0.5]`，波峰和波谷应留下空白。若把所有超出范围的值强制设成边界值，图中会出现并不存在的水平线。对不连续的函数，分母为零时应跳过该点。如果还要连接相邻样本，应同时切断前一段折线。

一列一个样本可能遗漏狭窄的特征。可先缩小横轴区间再重绘，比较两次结果。显示缩放只放大已有像素，不会增加函数的采样点。

绘制倒数函数时，除了当前自变量，还要检查相邻自变量。下例的窗口关于零对称，没有任何一次采样恰好取到 `x == 0`，但极点仍位于第 63 和 64 列之间。跨过这两列连线会把两支曲线错误地接在一起。

```python
import casioplot as cp

cp.clear_screen()
for col in range(128):
    x = -4 + 8 * col / 127
    if x == 0:
        continue
    y = 1 / x
    if -3 <= y <= 3:
        row = int((3 - y) * 63 / 6 + 0.5)
        cp.set_pixel(col, row)
cp.show_screen()
```

程序逐点绘制，裁切区域保持空白。若改成相邻点连线，遇到值被裁掉或相邻两个横坐标异号时，都应放弃前一个连接点。

另一种问题是采样间隔本身掩盖了周期。在 `[0, 1]` 上取 `x = col / 127`，函数 `sin(2*pi*127*x)` 每走一列就恰好转过一整圈。128 个样本全在零附近。若频率改为 128，各点又恰好与频率为 1 时相同，屏幕上出现了一条缓慢变化的曲线。这种现象称为混叠。

若要表现每一小段内波动的范围，可以把横轴分成 128 个小区间，分别在每个区间内部多取几个样本，画出最小值和最大值之间的一条竖线。这里一列代表一段区间，所以分母改为 128。

```python
import math
import casioplot as cp

def wave(x):
    return (1 - x) * math.sin(80 * math.pi * x)

cp.clear_screen()
for col in range(128):
    lo, hi = 63, 0
    for j in range(8):
        x = (col + (j + 0.5) / 8) / 128
        row = int(32 - 30 * wave(x) + 0.5)
        lo = min(lo, row)
        hi = max(hi, row)
    for row in range(lo, hi + 1):
        cp.set_pixel(col, row)
cp.show_screen()
```

从左到右波幅逐渐缩小。每列八次求值只能反映这八点间的幅度，极窄的尖峰仍可能落在相邻样本之间。若横坐标是时间，这幅图也没有保留同一列内各个读数的先后次序。
