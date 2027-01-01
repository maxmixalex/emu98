# 12. 标准库概览

Python 解释器带有一些可以直接调用的[内置函数](python-11-builtins.zh_CN.md)。其他函数由模块提供。下面介绍计算器上用于数学运算和随机选择的两个标准模块。

<a id="section-1"></a>

## 12.1. 数学

[`math`](python-13-math.zh_CN.md) 模块提供对用于浮点数学运算的下层 C 库函数的访问：

```pycon
>>> import math
>>> print("{:.6f}".format(math.cos(math.pi / 4)))
0.707107
>>> math.log(1024, 2)
10.0
```

[`math`](python-13-math.zh_CN.md) 的三角函数使用弧度，反三角函数的返回值也以弧度为单位。计算器其他模式中的角度设置不影响这些函数。用两个坐标分量求方向时，`atan2` 可以根据两个参数的符号确定象限。

```python
import math

east, north = 3, 4
distance = math.sqrt(east**2 + north**2)
bearing = math.atan2(east, north) * 180 / math.pi
print(distance)
print("{:.1f}".format(bearing % 360))
```

通常 `atan2(y, x)` 所求的角从正 `x` 轴逆时针量起。将北向分量作为第二个参数、东向分量作为第一个参数，就得到从正北向东量起的方位角。`% 360` 把结果归入从 0 度到 360 度的左闭右开区间。东移 3 千米、北移 4 千米时，距离为 5 千米，方位角约为 36.9 度。两分量都为零时，方向没有定义。参阅[数学函数](python-13-math.zh_CN.md)。

<a id="section-2"></a>

## 12.2. 随机选择

[`random`](python-13-random.zh_CN.md) 模块提供了进行随机选择的工具：

```pycon
>>> import random
>>> random.choice(['apple', 'pear', 'banana'])
'apple'
>>> random.randrange(6)
4
```

每次运行时选出的水果和整数可能不同。`random.randrange(6)` 从 `range(6)` 中选取一个整数，可能的结果为 0 至 5。`random.randint(1, 6)` 则包含两个端点，适合模拟掷骰子。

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

两枚骰子共有 36 种等可能的有序点数组合。点数和为 7 的有 6 种，和为 2 的只有 1 种。360 次试验中，这两项的期望次数分别是 60 和 10。若直接调用 `random.randint(2, 12)`，各个和会等可能地出现，得到的是另一种分布。详见[伪随机数](python-13-random.zh_CN.md)。

<a id="section-3"></a>

## 12.3. 复数

内置复数类型把实部和虚部分别保存在 `real` 和 `imag` 属性中。将复数看作平面向量时，乘以 `1j` 等价于绕原点逆时针旋转 90 度。

```python
z = 3 + 4j
for i in range(4):
    print(int(z.real), int(z.imag))
    z *= 1j
print(abs(z))
```

各点依次为 `(3, 4)`、`(-4, 3)`、`(-3, -4)` 和 `(4, -3)`。四次旋转后回到起点。内置函数 [`abs`](python-11-builtins.zh_CN.md#api-abs) 接受复数并返回它的模，这里为 `5.0`。[`math.sqrt`](python-13-math.zh_CN.md#api-math.sqrt) 等实函数只接受实数。

<a id="section-4"></a>

## 12.4. dir() 函数

内置函数 [`dir`](python-11-builtins.zh_CN.md#api-dir) 可以列出模块中定义的名称。例如，用生成器表达式选取 [`math`](python-13-math.zh_CN.md) 模块中以 `si` 开头的名称，再按字母顺序显示。

```pycon
>>> import math
>>> sorted(name for name in dir(math) if name.startswith("si"))
['sin', 'sinh']
```

名称列表不包含函数签名。有关参数、返回值和异常，请查阅[Python 标准库](python-library.zh_CN.md)。不同计算器提供的图形模块见[图形与显示](python-graphics.zh_CN.md)。
