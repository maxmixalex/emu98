# 16. 潮位表的查询与绘图

本章用一组模拟的潮位观测值编写两个程序。一个查询指定时刻的水位，另一个绘制一天的潮位曲线。两者共用一个模块，模块保存观测数据，并提供一个在相邻观测值之间作线性插值的函数。

<a id="section-1"></a>

## 16.1. 表的表示

每条记录是一个二元组 `(时刻, 高度)`。时刻用从零时起经过的分钟数表示，高度以厘米为单位。按时刻递增的次序将记录存入列表。表中最后一项的时刻为 1440，表示次日零时。将以下内容保存为 `tides.py`。

```python
levels = [
    (0, 80), (120, 130), (240, 205),
    (360, 225), (480, 160), (600, 95),
    (720, 65), (840, 105), (960, 175),
    (1080, 215), (1200, 190), (1320, 125),
    (1440, 80)
]

def height(rows, minute):
    left, a = rows[0]
    if minute < left:
        raise ValueError("before table")
    if minute == left:
        return a
    for i in range(1, len(rows)):
        right, b = rows[i]
        if minute <= right:
            part = (minute - left) / (right - left)
            return a + (b - a) * part
        left, a = right, b
    raise ValueError("after table")
```

`height` 要求表中至少有一条记录，时刻严格递增。相邻记录的间隔可以不同。例如，可以在第 720 分钟和第 840 分钟之间插入 `(735, 70)`，表示 12:15 的一次观测。函数只在表给出的时间范围内插值，范围以外的查询引发 `ValueError`。

<a id="section-2"></a>

## 16.2. 线性插值

循环开始时，`left` 和 `a` 分别是前一次观测的时刻和高度。每次迭代从下一条记录取出 `right` 和 `b`。如果查询时刻晚于 `right`，就用这条记录作为下一段的左端点。否则已找到包含查询时刻的区间。

以 03:00 为例。它是第 180 分钟，在第 120 分钟和第 240 分钟之间。已经过的时间占整个区间的 `(180 - 120) / (240 - 120)`，即一半。相应的高度为 `130 + (205 - 130) / 2`，即 167.5 厘米。退潮时 `b - a` 为负，同一公式仍然适用。

将查询程序和 `tides.py` 保存在同一目录。`divmod` 同时给出小时和剩余分钟数，格式说明符 `02d` 将两者补足两位。

```python
from tides import levels, height

for t in [180, 420, 720]:
    h, m = divmod(t, 60)
    label = "{:02d}:{:02d}".format(h, m)
    print(label, height(levels, t))
```

<a id="section-3"></a>

## 16.3. 坐标变换

图的横轴从第 4 列延伸到第 124 列，表示从当天零时到次日零时的 1440 分钟。相邻两列相隔 12 分钟。120 个区间共有 121 个端点，因此循环变量 `i` 从 0 取到 120，横坐标为 `4 + i`，查询时刻为 `12 * i`。

第 60 行代表 0 厘米，第 12 行代表 240 厘米。每上升 5 厘米，行号就减 1。对于表中的非负高度，`int(cm / 5 + 0.5)` 将离基线的距离舍入到最近的整行，恰好半行时取较大的距离。例如 167.5 厘米对应 33.5 行，舍入后为 34 行，故 03:00 的点位于 `(19, 26)`。

<a id="section-4"></a>

## 16.4. 绘制曲线

如果相邻两列的行号相差大于 1，每列只画一个点会使曲线断开。下面的程序用 `last` 保存上一列的行号，在当前列补齐两个行号之间的像素。把程序保存为与 `tides.py` 同目录的 `chart.py`。

```python
import casioplot as cp
from tides import levels, height

cp.clear_screen()
cp.draw_string(4, 0, "Level (cm)")
for x in range(4, 125, 5):
    cp.set_pixel(x, 60)

last = None
for i in range(121):
    x = 4 + i
    cm = height(levels, 12 * i)
    y = 60 - int(cm / 5 + 0.5)
    if last is None:
        last = y
    for row in range(min(y, last), max(y, last) + 1):
        if 12 <= row <= 60:
            cp.set_pixel(x, row)
    last = y
cp.show_screen()
```

第一列没有前一列，先令 `last` 等于当前行号。`range` 的第二个实参比两个行号中的较大者多 1，使线段两端都包含在内。即使两个行号相同，循环也执行一次。条件 `12 <= row <= 60` 把绘制范围限制在图内。

底边的刻度相隔五列，表示一小时。两个峰分别落在第 34 列和第 94 列，正午的低谷在第 64 列。相邻观测之间的直线只给出估计值。若两次观测之间还出现过更高的水位，曲线上不会显示这个峰。

<a id="section-5"></a>

## 16.5. 比较观测值

用原始记录比较上午和下午的最高读数，可以保留绘图时舍去的精度。生成器表达式按时刻筛选记录，`max` 的 `key` 实参指定比较高度。`max` 返回整条记录，因此仍能取得最高读数出现的时刻。

```python
from tides import levels

def level(row):
    return row[1]

early = max((r for r in levels if r[0] < 720), key=level)
late = max((r for r in levels if r[0] >= 720), key=level)
print(early, late)
print(early[1] - late[1], "cm")
```

```text
(360, 225) (1080, 215)
10 cm
```

表中两个最高读数分别出现在 06:00 和 18:00，相差 10 厘米。这里假定正午以前和正午起各有至少一条记录。若其中一组为空，相应的 `max` 调用会引发 `ValueError`。
