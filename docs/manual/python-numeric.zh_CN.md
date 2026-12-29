# 数值与随机数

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

<a id="section-2"></a>

## 模块

- [数学函数 math](python-13-math.zh_CN.md)
  - [数论与表示](python-13-math.zh_CN.md#section-1)
  - [幂函数与对数函数](python-13-math.zh_CN.md#section-2)
  - [三角函数](python-13-math.zh_CN.md#section-3)
  - [双曲函数](python-13-math.zh_CN.md#section-4)
  - [常量](python-13-math.zh_CN.md#section-5)
  - [定义域和错误](python-13-math.zh_CN.md#section-6)
  - [由角度计算分量](python-13-math.zh_CN.md#section-7)

- [伪随机数 random](python-13-random.zh_CN.md)
  - [生成器状态](python-13-random.zh_CN.md#section-1)
  - [整数和序列](python-13-random.zh_CN.md#section-2)
  - [实值分布](python-13-random.zh_CN.md#section-3)
  - [常见区间](python-13-random.zh_CN.md#section-4)
  - [不放回抽样](python-13-random.zh_CN.md#section-5)
  - [统计多次试验的结果](python-13-random.zh_CN.md#section-6)
