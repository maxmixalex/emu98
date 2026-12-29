# 伪随机数 random

[CASIO Python](python.zh_CN.md) » [库参考](python-library.zh_CN.md) » [数值与随机数](python-numeric.zh_CN.md) » 伪随机数 random  |  [上一页](python-13-math.zh_CN.md)  |  [下一页](python-graphics.zh_CN.md)

本模块的函数共享一个生成器状态。在同一实现上，设定同一初始状态并按相同顺序调用各函数，可以重现一组样本。

## 生成器状态

`random.seed(n)`

用整数 n 初始化生成器。在此实现中必须提供 n，省略时引发 `TypeError`。

`random.getrandbits(k)`

返回含 k 个随机位的非负整数。k 必须介于 1 和 32 之间，越界引发 `ValueError`。

## 整数和序列

`random.randrange(stop)`

`random.randrange(start, stop[, step])`

从对应的 `range` 中选一项。stop 不在取值范围内，且范围不得为空。

`random.randint(a, b)`

随机返回整数 n，满足 `a <= n <= b`。两个端点都可能取到。

`random.choice(seq)`

从非空序列中返回一项。传入空序列引发 `IndexError`。

## 实值分布

`random.random()`

返回区间 [0, 1) 内的浮点数。

`random.uniform(a, b)`

返回 a 与 b 之间均匀分布的浮点数。舍入会影响端点是否可取。

```python
import random
random.seed(42)
a = [random.randint(1, 6) for i in range(4)]
random.seed(42)
print(a == [random.randint(1, 6) for i in range(4)])  # True
```

## 常见区间

| 调用 | 可能取值 |
| --- | --- |
| `random.randrange(3)` | 0, 1, 2 |
| `random.randrange(1, 8, 2)` | 1, 3, 5, 7 |
| `random.randrange(6, 0, -2)` | 6, 4, 2 |
| `random.randint(2, 3)` | 2, 3 |

步长为 0，或沿给定步长无法取到任何元素时，`randrange` 引发 `ValueError`。以序列长度为上界选下标时，`randint(0, len(s))` 有可能等于序列长度。应使用 `randrange(len(s))`，或者直接用 `choice(s)` 选择元素。

## 不放回抽样

每次抽取一个位置，再用最后一项填补它。下一轮的候选区间缩小一个位置。这个算法复制一次输入序列，不会改变调用方传入的列表。

```python
import random

def draw(values, n):
    pool = list(values)
    if n < 0 or n > len(pool):
        raise ValueError("sample size")
    picked = []
    for i in range(n):
        j = random.randrange(len(pool))
        picked.append(pool[j])
        pool[j] = pool[-1]
        pool.pop()
    return picked

random.seed(42)
print(draw(range(1, 11), 3))
```

不放回针对原序列中的位置。若输入有多个相等的元素，抽到的值仍可能相同。要复现实验，除了种子，还应保留输入顺序和随机函数的调用顺序。
