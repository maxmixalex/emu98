# random - 生成伪随机数

该模块实现了各种分布的伪随机数生成器。

对于整数，可从一个范围中进行均匀选择。对于序列，可均匀选择一个随机元素。对于实数，可以在给定区间内按均匀分布取样。

基本函数 `random()` 在半开区间 `0.0 <= X < 1.0` 内均匀生成随机浮点数。计算器上的这些函数按位置接收实参，并共享同一个生成器状态。

| 类别 | 函数和常量 |
| --- | --- |
| 生成器状态 | [`seed`](python-13-random.zh_CN.md#api-random.seed)　[`getrandbits`](python-13-random.zh_CN.md#api-random.getrandbits) |
| 整数和序列 | [`randrange`](python-13-random.zh_CN.md#api-random.randrange)　[`randint`](python-13-random.zh_CN.md#api-random.randint)　[`choice`](python-13-random.zh_CN.md#api-random.choice) |
| 实值分布 | [`random`](python-13-random.zh_CN.md#api-random.random)　[`uniform`](python-13-random.zh_CN.md#api-random.uniform) |

<a id="section-1"></a>

## 生成器状态

<a id="api-random.seed"></a>

`random.seed(n)`

用整数 `n` 初始化随机数生成器并返回 `None`。`n` 为必需参数。在同一实现上，重用同一种子并按相同顺序调用生成器可以重现一组样本。应在抽样开始前设定种子。在循环内反复设置相同种子只会重复产生序列的首项。

```python
import random
random.seed(17)
first = random.randrange(100)
random.seed(17)
print(random.randrange(100) == first)  # True
```

<a id="api-random.getrandbits"></a>

`random.getrandbits(k)`

返回具有 `k` 个随机比特位的非负 Python 整数。k 必须介于 1 和 32 之间，越界引发 `ValueError`。结果满足 `0 <= n < 2 ** k`，最高位可以是 0。例如，`random.getrandbits(3)` 的取值为 0 至 7。下例把同一个三位整数拆成三个开关状态，从最低位开始读取。

```python
import random
n = random.getrandbits(3)
print(n)
print([n >> i & 1 for i in range(3)])
```

另一个模块导入 `random` 后，使用的也是同一个生成器。为图形随机选取一个标记也会改变随后的观测序列。要用相同的观测序列比较两种算法，可预先生成一份短样本，或在生成第二份观测序列之前重设种子。应把观测数据的生成与算法内部的随机选择分开。

<a id="section-2"></a>

## 整数和序列

<a id="api-random.randrange"></a>

`random.randrange(stop)`

从整数序列 `range(stop)` 中随机选取一项。上界不计入候选。`stop` 必须是正整数，零或负值引发 `ValueError`。`randrange(6)` 可能返回 0 至 5 中的任一值。

`random.randrange(start, stop[, step])`

返回从 `range(start, stop, step)` 随机选择的一个元素。

`stop` 不在取值范围内，且范围不得为空。各参数均为整数。默认步长为 1。步长为正时必须有 `start < stop`，步长为负时必须有 `start > stop`。参见内置类型 [range](python-11-builtins.zh_CN.md#api-range)。

如果候选序列为空，引发 `ValueError`。即使浮点数恰好有整数值，`random.randrange(1.0, 5)` 也会引发 `TypeError`。

<a id="api-random.randint"></a>

`random.randint(a, b)`

返回随机整数 `N` 满足 `a <= N <= b`。相当于 `randrange(a, b+1)`。两个端点都可能取到。若 `a == b`，结果就是该整数。模拟一枚普通六面骰子可用 `random.randint(1, 6)`。

<a id="api-random.choice"></a>

`random.choice(seq)`

从非空序列 `seq` 返回一个随机元素。如果 `seq` 为空，则引发 `IndexError`。函数选取序列中的一个位置并返回该位置上的元素。原序列保持不变。例如，从 `['A', 'A', 'B']` 中抽取时，有两个位置对应 `'A'`，因此抽到 `'A'` 的概率为 2/3。

当各个结果的权重为整数时，可以在总区间内抽取一个下标，再与各项的累计上界比较。若权重依次为 2、3、1，则下标 0 和 1 对应第一项，2 至 4 对应第二项，5 对应第三项。无须按权重重复存储各个元素。

```python
import random

def choose():
    n = random.randrange(6)
    if n < 2:
        return "A"
    if n < 5:
        return "B"
    return "C"

random.seed(17)
print([choose() for i in range(6)])
```

每次抽取都不根据已有次数修改权重，因此六次抽取可以连续得到相同的标签。若要求结果恰含两个 A、三个 B、一个 C，只让次序随机，应对这六个位置做不放回抽样。

<a id="section-3"></a>

## 实值分布

<a id="api-random.random"></a>

`random.random()`

返回 `0.0 <= X < 1.0` 范围内的下一个随机浮点数。用 `random.random() < p` 模拟概率为 `p` 的事件，其中 `0 <= p <= 1`。严格小于号使 `p` 为 0 时事件不发生，为 1 时必然发生。

<a id="api-random.uniform"></a>

`random.uniform(a, b)`

返回一个随机浮点数 *`N`* ，当 `a <= b` 时 `a <= N <= b`，当 `b < a` 时 `b <= N <= a` 。

终点值 `b` 可能包括或不包括在该范围内，具体取决于表达式 `a + (b-a) * random()` 的浮点舍入结果。

例如，在测量值 x 上叠加幅度不超过 0.5 的均匀扰动，可用 `x + random.uniform(-0.5, 0.5)`。若需要等可能的整数，应直接用 `randint`。将实数四舍五入到相邻整数时，两端的区间通常只有中间区间的一半宽。

```python
import random

values = [12, 15, 14]
for x in values:
    print(x + random.uniform(-0.5, 0.5))
```

<a id="section-4"></a>

## 常见区间

| 调用 | 可能取值 |
| --- | --- |
| `random.randrange(3)` | 0, 1, 2 |
| `random.randrange(1, 8, 2)` | 1, 3, 5, 7 |
| `random.randrange(6, 0, -2)` | 6, 4, 2 |
| `random.randint(2, 3)` | 2, 3 |

步长为 0，或沿给定步长无法取到任何元素时，`randrange` 引发 `ValueError`。以序列长度为上界选下标时，`randint(0, len(s))` 有可能等于序列长度。应使用 `randrange(len(s))`，或者直接用 `choice(s)` 选择元素。

| 调用 | 结果 | 原因 |
| --- | --- | --- |
| `random.randrange(5, 6)` | `5` | 区间只含起点 |
| `random.randrange(5, 5)` | `ValueError` | 起点与终点相同 |
| `random.randrange(1, 5, -1)` | `ValueError` | 步长方向与区间相反 |
| `random.choice([])` | `IndexError` | 没有可供选择的位置 |
| `random.getrandbits(0)` | `ValueError` | 至少需要一位 |

<a id="section-5"></a>

## 示例 - 不放回抽样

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

输入为序列时，第 `i` 轮结束后满足 `len(pool) == len(values) - i`。池中恰好剩余仍可抽取的那些位置，只是顺序可能改变。用末项填补被选中的位置，可省去整体移动后续元素的操作。如果选中项恰为末项，赋值只会把它写回原处，随后直接弹出。

`n == 0` 时循环不执行，结果为空。若初始 `n == len(pool)`，每个原始位置都出现一次。程序在抽取随机数之前检查样本量，因此无效请求不会推进生成器。

<a id="section-6"></a>

## 示例 - 统计多次试验的结果

下例掷骰子 120 次。只保留六个计数器，每次试验把点数减 1 作为列表下标。

```python
import random
random.seed(12)
counts = [0] * 6
for i in range(120):
    face = random.randint(1, 6)
    counts[face - 1] += 1
print(counts)
print(sum(counts))  # 120
```

设骰子各面等可能、每次投掷相互独立。点数为 1 的次数具有二项分布，其均值为 `120 / 6`，即 20，方差为 `120 * (1/6) * (5/6)`，标准差约 4.08。某一次运行中有的点数出现 16 次、有的出现 24 次，与这样的波动范围相符。

六个计数的和恒为 120，所以它们彼此相关。若要估计某一面的概率，使用该面的计数除以总次数。要估计两个骰子的点数和分布，则每一轮调用两次 `randint(1, 6)`，用点数和减 2 作为下标。此时一共需要 11 个计数器。7 有六种有序组合，而 2 和 12 各只有一种，点数和并不均匀。
