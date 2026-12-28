# 13. math 与 random 模块

## math

`import math`

三角函数的角参数和反三角函数的返回值以弧度表示，不受 BASIC 角度设置影响。`math.pi` 和 `math.e` 分别是 π 和自然对数底的浮点近似值。

| 函数 | 返回值 |
| --- | --- |
| `ceil(x)`、`floor(x)` | 分别为不小于 x 的最小整数、不大于 x 的最大整数 |
| `fabs(x)`、`fmod(x, y)` | 绝对值、符号随被除数 x 的浮点余数 |
| `modf(x)` | 由小数部分和整数部分组成的二元组，两项均为浮点数 |
| `frexp(x)`、`ldexp(m, e)` | 将 x 分解为 (m, e)，或还原为 `m * 2**e` |
| `sqrt(x)`、`pow(x, y)`、`exp(x)` | 平方根、x 的 y 次幂、e 的 x 次幂 |
| `log(x[, base])`、`log10(x)` | 自然对数或指定底数的对数、常用对数 |
| `sin(x)`、`cos(x)`、`tan(x)` | 正弦、余弦、正切 |
| `asin(x)`、`acos(x)`、`atan(x)` | 反正弦、反余弦、反正切 |
| `atan2(y, x)` | 向量 (x, y) 的方向角，保留象限信息 |
| `sinh(x)`、`cosh(x)`、`tanh(x)` | 双曲正弦、双曲余弦、双曲正切 |

`math.sqrt(-1)` 引发 `ValueError`。本模块不含 `math.isqrt`、`math.gcd` 和 `math.radians`。角度乘以 `math.pi / 180` 即得弧度。

```python
import math
m, e = math.frexp(12)
print(math.ldexp(m, e) == 12)  # True
print(math.log(8, 2))          # 3
```

## random

`import random`

| 函数 | 返回值 |
| --- | --- |
| `seed(n)` | 用整数初始化生成器。省略 n 引发 TypeError。 |
| `getrandbits(k)` | 含 k 个随机位的非负整数。k 超过 32 引发 ValueError。 |
| `random()` | 区间 [0, 1) 内的浮点数 |
| `uniform(a, b)` | a 与 b 之间的浮点数 |
| `randrange(stop)`、`randrange(start, stop[, step])` | 从相应的 range 取一项，不含 stop。 |
| `randint(a, b)` | a 到 b 的整数，包含两个端点 |
| `choice(seq)` | 非空序列中的一项 |

```python
import random
random.seed(42)
print(random.choice("ABC"))
print(random.randrange(1, 10, 2))
```

[目录](python.zh_CN.md)　[‹ 内置类型与方法](python-12-methods.zh_CN.md)　[casioplot 模块 ›](python-14-plot.zh_CN.md)
