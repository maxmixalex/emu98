# 数值与随机数

[CASIO Python](python.zh_CN.md) » [库参考](python-library.zh_CN.md) » 数值与随机数  |  [上一页](python-12-types-exceptions.zh_CN.md)  |  [下一页](python-13-math.zh_CN.md)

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
