# 数字和数学模块

本章介绍的模块提供与数字和数学相关的函数和数据类型。`math` 模块包含浮点数的各种数学函数。`random` 模块提供生成伪随机数和从序列中抽样的函数。

- [math - 数学函数](python-13-math.zh_CN.md)
  - [浮点算术](python-13-math.zh_CN.md#section-1)
  - [幂函数与对数函数](python-13-math.zh_CN.md#section-2)
  - [三角函数](python-13-math.zh_CN.md#section-3)
  - [双曲函数](python-13-math.zh_CN.md#section-4)
  - [常量](python-13-math.zh_CN.md#section-5)
  - [定义域和错误](python-13-math.zh_CN.md#section-6)
  - [由角度计算分量](python-13-math.zh_CN.md#section-7)
- [random - 生成伪随机数](python-13-random.zh_CN.md)
  - [生成器状态](python-13-random.zh_CN.md#section-1)
  - [整数和序列](python-13-random.zh_CN.md#section-2)
  - [实值分布](python-13-random.zh_CN.md#section-3)
  - [常见区间](python-13-random.zh_CN.md#section-4)
  - [不放回抽样](python-13-random.zh_CN.md#section-5)
  - [统计多次试验的结果](python-13-random.zh_CN.md#section-6)

<a id="section-1"></a>

## 选择接口

| 要求 | 接口 | 说明 |
| --- | --- | --- |
| 求非负实数平方根 | `math.sqrt(x)` | 负数不在定义域内 |
| 保留整数结果的乘方 | `n ** k` | `n` 与 `k` 为整数且 `k >= 0` |
| 由两条直角边求方向 | `math.atan2(y, x)` | 先传纵坐标，结果为弧度 |
| 均匀选取序列中的一项 | `random.choice(s)` | 序列须非空 |
| 在索引范围内取样 | `random.randrange(n)` | 可取 0，不含 `n` |

```python
import math
x, y = -3, 4
distance = math.sqrt(x * x + y * y)
angle = math.atan2(y, x) * 180 / math.pi
print(distance, angle)
```

结果为 5 和约 126.87 度。只用 `atan(y/x)` 会丢失象限信息，在 `x == 0` 时还会引发除零错误。

计算距离时可以避免直接对较大的分量求平方。先提取两分量中较大的绝对值 `m`。当 `m` 非零时，缩放后的两个分量绝对值都不超过 1，其中至少一个等于 1，所以平方和在 1 至 2 之间。求平方根之后再恢复原来的单位。

```python
import math

def length(x, y):
    m = max(abs(x), abs(y))
    if m == 0:
        return 0.0
    u = x / m
    v = y / m
    return m * math.sqrt(u*u + v*v)

print(length(-3, 4))  # 5.0
print(length(0, 0))   # 0.0
```

这种缩放可降低中间平方值溢出的风险，最终长度仍须在浮点数表示范围内。零向量的长度有明确定义，可以直接返回零，避免除数为零。此时的方向则没有唯一取值。

进行数值试验时，先给随机数生成器设置一次种子，再用已知界限检验计算结果。在横纵坐标都为 `[-1, 1]` 的正方形内，随机点到中心的距离最大为 `sqrt(2)`。若只统计内切单位圆内的点，直接比较距离平方与 1 即可，每次迭代可省去一次开方。

若 `x` 和 `y` 表示两次观测之间的坐标差，`distance` 就是位移的大小。当两者均为零时，距离为零，方向无定义。求方向前用 `if x or y:` 排除这种情况。要把角度值限制在一周内，可用 `angle % 360` 将负角折算为正角。

随机数也可用于数值估计。若在正方形 `[0, 1] × [0, 1]` 中均匀取点，满足 `x*x + y*y <= 1` 的区域为单位圆的四分之一。每个点只需保留到完成这一次判断为止。

```python
import random

def estimate(n):
    if n <= 0:
        raise ValueError("sample size")
    hits = 0
    for i in range(n):
        x = random.random()
        y = random.random()
        if x*x + y*y <= 1:
            hits += 1
    return 4 * hits / n

print(estimate(500))
```

这个估计量的平均误差尺度随样本量的平方根倒数变化。将样本数从 500 增至 2000，典型的波动约减半。单次运行的误差仍可能增大。程序中实际需要圆周率时，直接用 [math.pi](python-13-math.zh_CN.md#api-math.pi)。
