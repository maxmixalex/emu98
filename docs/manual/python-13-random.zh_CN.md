# random — 生成伪随机数

[CASIO Python](python.zh_CN.md) » random — 生成伪随机数　|　[上一页](python-13-math.zh_CN.md)　|　[下一页](python-14-plot.zh_CN.md)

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

[CASIO Python](python.zh_CN.md) » random — 生成伪随机数　|　[上一页](python-13-math.zh_CN.md)　|　[下一页](python-14-plot.zh_CN.md)
