# 16. Querying and plotting a tide table

In this chapter we use a set of simulated tide observations to write two programs. One looks up the water level at a given time and the other plots the tide over a day. They share a module containing the observations and a function for linear interpolation between consecutive readings.

<a id="section-1"></a>

## 16.1. Representing the table

Each record is a pair `(time, height)`. Time is measured in minutes from midnight and height in centimetres. The records are stored in a list in increasing order of time. The last time, 1440, denotes midnight on the following day. Save the following definitions in `tides.py`.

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

The function `height` requires at least one record, with times in strictly increasing order. Intervals may vary in length. For example, a reading at 12:15 could be inserted as `(735, 70)` between minutes 720 and 840. The function interpolates only within the time span of the table. Queries outside this span raise `ValueError`.

<a id="section-2"></a>

## 16.2. Linear interpolation

At the start of the loop, `left` and `a` hold the time and height of the previous observation. Each iteration unpacks the next record into `right` and `b`. If the requested time is later than `right`, this record becomes the left endpoint of the next interval. Otherwise the interval contains the requested time.

For example, 03:00 is minute 180, between minutes 120 and 240. The fraction of the interval elapsed is `(180 - 120) / (240 - 120)`, or one half. The corresponding height is `130 + (205 - 130) / 2`, or 167.5 centimetres. The same formula applies on a falling tide, when `b - a` is negative.

Save the query program in the same directory as `tides.py`. The call to `divmod` returns the hours and remaining minutes together. The format specification `02d` pads each number to two digits.

```python
from tides import levels, height

for t in [180, 420, 720]:
    h, m = divmod(t, 60)
    label = "{:02d}:{:02d}".format(h, m)
    print(label, height(levels, t))
```

<a id="section-3"></a>

## 16.3. Coordinate transformation

The horizontal axis spans columns 4 to 124 and represents the 1440 minutes between successive midnights. Adjacent columns are 12 minutes apart. The 120 intervals have 121 endpoints, so `i` runs from 0 through 120, the horizontal coordinate is `4 + i` and the query time is `12 * i`.

Row 60 represents 0 centimetres and row 12 represents 240. A rise of 5 centimetres decreases the row number by one. For the non-negative heights in this table, `int(cm / 5 + 0.5)` rounds the distance from the baseline to the nearest row, with ties rounded upwards. A height of 167.5 centimetres is 33.5 rows above the baseline, rounded to 34 rows. The point for 03:00 is therefore `(19, 26)`.

<a id="section-4"></a>

## 16.4. Drawing the curve

If the rows in adjacent columns differ by more than one, plotting a single point per column leaves gaps. The following program saves the previous row in `last` and fills the intervening pixels in the current column. Save it as `chart.py` alongside `tides.py`.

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

For the first column, initialize `last` to the current row. The second argument to `range` exceeds the larger row by one, including both ends of each segment. Even if the two rows coincide, the loop executes once. The condition `12 <= row <= 60` clips the line to the plot.

Ticks along the baseline are five columns apart, representing one hour. The peaks fall in columns 34 and 94, with the midday low in column 64. The straight segments between observations give estimates. A higher peak occurring between two observations would be absent from the plot.

<a id="section-5"></a>

## 16.5. Comparing observations

Comparing the highest morning and afternoon readings in the original records preserves the precision lost in plotting. Generator expressions select the records by time, while the `key` argument of `max` selects the height for comparison. The result is the entire record, including the time of the highest reading.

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

The highest readings in the two groups occur at 06:00 and 18:00 and differ by 10 centimetres. The program assumes at least one observation before noon and one at or after noon. If either group is empty, the corresponding call to `max` raises `ValueError`.
