# 16. 从一张潮位表到一幅图

假如一张表每隔两小时给出一次水位，想从小小的显示屏上看出一天的涨落，直接把表中的数字连起来就可以得到一幅有用的图。这个程序要解决三个相互独立的问题。怎样表示一项观测，怎样在两个观测时刻之间估算水位，以及怎样把一天的变化放进 128 列像素中。

下面用一组虚构的读数作图。曲线上只有记录时刻的高度来自表中，其余点是直线插值得到的。图上不可能看出在两次观测之间是否还出现过一个峰。

<a id="section-1"></a>

## 16.1. 选择数据表示

一对整数分别记录从零时起的分钟数和以厘米为单位的高度。这样写略长，却不要求相邻记录等间隔，在中午加一条 12:15 的读数也无须改变程序。把数据和对它的查询放在 `tides.py` 中。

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

表中至少要有一项，时刻按严格递增的顺序排列。末尾那一项给出第二天零时的水位。写成 `1440` 可使整个序列一直向前。若把它又写成零，末段的两个端点就会颠倒。

<a id="section-2"></a>

## 16.2. 在两次观测之间

开始考察一段时，`left` 和 `right` 是两次观测的时刻，`a` 和 `b` 是相应的高度。若所求时刻还在这段以后，就把右端作为下一段的左端。第一段包含所求时刻时，`part` 便是已经走过这段时间的几分之几。把高度差乘以这个比例，再加到起始高度上，就得到了估计值。

先在同一目录用一份很短的程序来查询。取 03:00 也就是第 180 分钟，左右两端是 02:00 和 04:00，各相距一小时。插值得到 `130 + (205 - 130) / 2`，即 167.5 厘米。退潮时 `b - a` 为负，同一公式仍然适用。

```python
from tides import levels, height

for t in [180, 420, 720]:
    h, m = divmod(t, 60)
    label = "{:02d}:{:02d}".format(h, m)
    print(label, height(levels, t))
```

<a id="section-3"></a>

## 16.3. 留出坐标和标题的位置

采用第 12 到 60 行显示曲线，顶部留给标题，左右各留几列。一天正好有 1440 分钟，若每列表示 12 分钟，全程共有 120 个间隔。因此从第 4 列开始，第二天零时落在第 124 列。两个端点都要画，共取 121 个样本。

高度从 0 到 240 厘米，分成 48 个间隔。每上升 5 厘米，像素就应向上移动一行。行号向下增大，所以要从底部行号中减去折算后的高度。这一比例尺对所有日子保持不变时，两张图上的高度可以直接比较。

<a id="section-4"></a>

## 16.4. 绘制曲线

曲线在相邻两列间有时会跳两行。若每列只画一点，中间就会出现空隙。可以记下前一列的行号，在当前列补齐两个行号之间的点。将下面的程序另存为 `chart.py`，和 `tides.py` 放在一起运行。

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

第一列没有前一列，故把 `last` 先设成当前行，内层循环就只画一点。以后即使两列高度相同，`range` 的上限加了 1，也能留下一个点。底边相邻两点相隔五列，代表一个小时。第一座峰靠近第 34 列，中午的低谷在第 64 列，第二座峰靠近第 94 列。

<a id="section-5"></a>

## 16.5. 从图回到数据

每一行代表五厘米，因此想知道两次最高水位相差多少，直接在表中找比从图上数格子更合适。`max` 的 `key` 实参用来指定比较哪个字段。它返回的是整条记录，时刻和高度都保留了下来。

```python
from tides import levels

def level(row):
    return row[1]

early = max((r for r in levels if r[0] < 720), key=level)
late = max((r for r in levels if r[0] >= 720), key=level)
print(early, late)
print(early[1] - late[1], "cm")
```

早晨和傍晚的最高读数分别为 225 和 215 厘米，相差 10 厘米。改用另一张表时，这段程序要求正午以前和正午起各有至少一条记录。查询、作图和比较都使用同一份数据，而各自对数据的要求不同，这正是把它们分开书写的好处。
