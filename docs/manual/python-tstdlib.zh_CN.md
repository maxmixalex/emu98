# 12. 浏览标准库

Python 提供了一些随时可以调用的函数，比如 `abs`、`sum` 和 `len`。另一些功能按用途收在模块里，导入以后才使用。计算器随系统提供的模块很少，因而只要熟悉几个例子，就可以对随手可用的工具有一个相当清楚的了解。

<a id="section-1"></a>

## 12.1. 数学函数

假定从一个点向东走了 3 千米，再向北走了 4 千米。现在位置到起点的直线距离可由勾股定理求出。方向稍微麻烦些，必须分清在起点的哪一侧。

```python
import math

east, north = 3, 4
distance = math.sqrt(east**2 + north**2)
bearing = math.atan2(east, north) * 180 / math.pi
print(distance)
print("{:.1f}".format(bearing % 360))
```

距离为 5 千米，方位角约为 36.9 度。通常 `atan2(y, x)` 所求的角从正 `x` 轴逆时针量起。这里把北向分量放在第二个位置、东向分量放在第一个位置，得到的角便从正北向东量起。`% 360` 把负角换成相同方向的非负角。当两个分量都为零时，两点重合，谈不上方位。

`math` 中的三角函数使用弧度，计算器其他模式中的角度设置不会改变它们的自变量。反三角函数的值也以弧度表示。完整列表及取值范围见[数学函数](python-13-math.zh_CN.md)。

<a id="section-2"></a>

## 12.2. 随机选择

内置模块 `random` 可以从非空序列中随机取一项，或在给定的区间中产生数。拿掷两枚骰子来说，每一枚都有 1 至 6 六种可能。直接从 2 至 12 选一个数会把所有总点数看得同样可能，而和为 7 的组合显然比和为 2 的组合多。

```python
import random

counts = [0] * 13
for i in range(360):
    a = random.randint(1, 6)
    b = random.randint(1, 6)
    counts[a + b] += 1
for total in range(2, 13):
    print(total, counts[total])
```

这里故意不用列表的前两格，让下标和实际点数相同。每组有序点数对的概率是 1/36。和为 7 的点数对有六组，360 次中平均会出现 60 次。某次运行的次数自然会有出入。关于选取整数时两端是否包含在内，见[伪随机数](python-13-random.zh_CN.md)。

<a id="section-3"></a>

## 12.3. 复数

复数直接属于语言中的数字类型。习惯用平面坐标表示向量时，乘以虚数单位 `1j` 是把向量逆时针转过直角的一种简短写法。

```python
z = 3 + 4j
for i in range(4):
    print(int(z.real), int(z.imag))
    z *= 1j
print(abs(z))
```

第一个点是 `(3, 4)`，接着依次是 `(-4, 3)`、`(-3, -4)` 和 `(4, -3)`。四次旋转后回到原来的位置，长度仍为 5。内置函数 `abs` 能求复数的模。`math` 中的实函数接受实数，不能把一个复数直接传给 `math.sqrt`。

<a id="section-4"></a>

## 12.4. 查找可用的模块

要了解某个模块中是否有想用的函数，可以先在 SHELL 中导入模块，再查看它提供的名称。下面只列出名字以 `s` 开头的那部分。

```text
>>> import math
>>> sorted(name for name in dir(math) if name.startswith("s"))
['sin', 'sinh', 'sqrt']
```

从 `dir` 能看出哪些名称可用，参数的次序和返回值要查[库参考](python-library.zh_CN.md)。在 Graph 35+E II 上还可以用 `turtle` 和 `matplotlib.pyplot`。要把图带到另外两款机型上，三个机型共有的 `casioplot` 提供了直接操作像素的办法。
