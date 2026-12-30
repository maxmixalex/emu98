# 16. From a tide table to a graph

Suppose we have a table of water levels at two-hour intervals. Joining the figures in the table is enough to give a useful picture of the rise and fall over a day on a small display. The program has three distinct concerns. We need a representation of an observation, a way of estimating a level between observations and a way of fitting a day into 128 columns of pixels.

We shall plot an invented series of readings. Only the heights at the observation times come from the table. Straight lines supply all the intermediate points. The graph cannot reveal whether another peak occurred between readings.

<a id="section-1"></a>

## 16.1. Choosing a representation

A pair of integers records the minutes from midnight and the height in centimetres respectively. This costs a little extra space but does not require equal intervals. A reading at 12:15 fits without changing the program. Put the data and the query function in `tides.py`.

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

The table must have at least one entry and times must be strictly increasing. Its last entry is midnight at the start of the following day. Writing `1440` keeps the sequence moving forward. Writing zero again would reverse the ends of the last interval.

<a id="section-2"></a>

## 16.2. Between observations

For each interval, `left` and `right` give the times and `a` and `b` the corresponding heights. If the requested time lies beyond this interval, its right end becomes the left end of the next one. In the first interval containing the requested time, `part` gives the fraction of that interval already elapsed. Add that fraction of the change in height to the starting height to obtain the estimate.

Begin with a short program in the same directory. At 03:00, or minute 180, the neighbouring observations at 02:00 and 04:00 are each an hour away. The estimate is `130 + (205 - 130) / 2`, or 167.5 centimetres. On the ebb `b - a` is negative and the same formula still applies.

```python
from tides import levels, height

for t in [180, 420, 720]:
    h, m = divmod(t, 60)
    label = "{:02d}:{:02d}".format(h, m)
    print(label, height(levels, t))
```

<a id="section-3"></a>

## 16.3. Leaving space for labels and axes

Use rows 12 through 60 for the curve, leaving a band at the top for a heading and a few columns on either side. There are 1440 minutes in a day. At 12 minutes per column the day spans 120 intervals. Starting in column 4 puts the next midnight in column 124. Including both ends requires 121 samples.

The height range from 0 through 240 centimetres spans 48 intervals. Each rise of 5 centimetres should move the point up one row. Since row numbers increase downwards, subtract the scaled height from the bottom row. Keeping this scale from one day to the next allows direct visual comparison.

<a id="section-4"></a>

## 16.4. Drawing the curve

The curve sometimes changes by two rows between successive columns. Drawing just one point in each column would leave gaps. Remember the previous row and fill the span between the two rows in the current column. Save the following as `chart.py` and run it alongside `tides.py`.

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

The first column has no predecessor, so we initialise `last` to the current row. The inner loop draws just one point. Adding one to the stop argument of `range` similarly leaves one point wherever two heights agree. The dots along the bottom are five columns apart, an hour of time. The first peak is near column 34, the midday trough in column 64 and the second peak near column 94.

<a id="section-5"></a>

## 16.5. Going back from the graph to the data

Each row represents five centimetres. For the difference between the two high readings it is better to consult the table than to count squares in the drawing. The `key` argument of `max` chooses the field to compare. The result is a complete record, retaining both the time and the height.

```python
from tides import levels

def level(row):
    return row[1]

early = max((r for r in levels if r[0] < 720), key=level)
late = max((r for r in levels if r[0] >= 720), key=level)
print(early, late)
print(early[1] - late[1], "cm")
```

The high readings are 225 and 215 centimetres, a difference of 10 centimetres. For a different table this program requires at least one observation before noon and one at or after noon. The query, the graph and the comparison all use one source of data, yet each places different demands on it. Keeping them separate makes those differences explicit.
