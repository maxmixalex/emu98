# math - 数学函数

该模块提供了对通用数学函数和常量的访问，包括由 C 标准所定义的。

这些函数不适用于复数。收到异常而非复数结果可以更早地检测出意外用作参数的复数，从而让程序员能够确定它是如何产生的。要计算复数的模，使用内置函数 [abs](python-11-builtins.zh_CN.md#api-abs)。

该模块提供了以下函数。除非另有明确说明，否则返回值均为浮点数。计算器上的 `math` 按位置接收实参。

| 类别 | 函数和常量 |
| --- | --- |
| 浮点算术 | [`ceil`](python-13-math.zh_CN.md#api-math.ceil)　[`floor`](python-13-math.zh_CN.md#api-math.floor)　[`fabs`](python-13-math.zh_CN.md#api-math.fabs)　[`fmod`](python-13-math.zh_CN.md#api-math.fmod)　[`frexp`](python-13-math.zh_CN.md#api-math.frexp)　[`ldexp`](python-13-math.zh_CN.md#api-math.ldexp)　[`modf`](python-13-math.zh_CN.md#api-math.modf) |
| 幂函数与对数函数 | [`exp`](python-13-math.zh_CN.md#api-math.exp)　[`log`](python-13-math.zh_CN.md#api-math.log)　[`log10`](python-13-math.zh_CN.md#api-math.log10)　[`pow`](python-13-math.zh_CN.md#api-math.pow)　[`sqrt`](python-13-math.zh_CN.md#api-math.sqrt) |
| 三角函数 | [`sin`](python-13-math.zh_CN.md#api-math.sin)　[`cos`](python-13-math.zh_CN.md#api-math.cos)　[`tan`](python-13-math.zh_CN.md#api-math.tan)　[`asin`](python-13-math.zh_CN.md#api-math.asin)　[`acos`](python-13-math.zh_CN.md#api-math.acos)　[`atan`](python-13-math.zh_CN.md#api-math.atan)　[`atan2`](python-13-math.zh_CN.md#api-math.atan2) |
| 双曲函数 | [`sinh`](python-13-math.zh_CN.md#api-math.sinh)　[`cosh`](python-13-math.zh_CN.md#api-math.cosh)　[`tanh`](python-13-math.zh_CN.md#api-math.tanh) |
| 常量 | [`pi`](python-13-math.zh_CN.md#api-math.pi)　[`e`](python-13-math.zh_CN.md#api-math.e) |

<a id="section-1"></a>

## 浮点算术

<a id="api-math.ceil"></a>

`math.ceil(x)`

返回 `x` 的向上取整，即大于或等于 `x` 的最小的整数。例如，`math.ceil(2.25)` 为 `3`，`math.ceil(-2.25)` 为 `-2`。每行放 8 个数时，`math.ceil(n / 8)` 给出容纳 n 个数所需的行数。

<a id="api-math.floor"></a>

`math.floor(x)`

返回 `x` 的向下取整，小于或等于 `x` 的最大整数。负数向下取整与向零截断不同。例如，`math.floor(-2.25)` 为 `-3`，而 [int](python-11-builtins.zh_CN.md#api-int) 将同一数值截断为 `-2`。若 x 已是整数，向上和向下取整得到相同的值。

<a id="api-math.fabs"></a>

`math.fabs(x)`

返回 `x` 的绝对值。例如，`math.fabs(-3)` 为 `3.0`。若希望对整数运算并保留整数结果，使用内置函数 [abs](python-11-builtins.zh_CN.md#api-abs)。

<a id="api-math.fmod"></a>

`math.fmod(x, y)`

返回 `x / y` 的以浮点表示的余数，如平台的 C 库函数 `fmod(x, y)` 所定义的。请注意 Python 表达式 `x % y` 可能不会返回相同的结果。 C 标准的目的是 `fmod(x, y)` 完全地（在数学概念中；精度无限）等于 `x - n*y` 对于整数 `n` 使得结果具有与 `x` 相同的正负号和小于 `abs(y)` 的量级。 Python 的 `x % y` 则返回与具有 `y` 相同的正负号的结果，而对浮点参数来说可能不是完全可计算的。

除数不得为零。下面将负角度换算到一周之内。若要求结果落在 `[0, 360)`，用正数 360 作 `%` 的除数。

```python
import math
print(math.fmod(-370, 360))  # -10.0
print(-370 % 360)            # 350
```

<a id="api-math.frexp"></a>

`math.frexp(x)`

以 `(m, e)` 对的形式返回 *`x`* 的尾数和指数。如果 *`x`* 是一个有限非零数字，则 *`m`* 是一个满足 `0.5 <= abs(m) < 1.0` 的浮点数，且整数 *`e`* 满足 `x == m * 2**e` 精确成立。否则，返回 `(x, 0)`。这用于以可移植的方式“分离”浮点数的内部表示。

输入为零时返回 `(0.0, 0)`。指数表示二进制尺度，与小数位数无关。例如 8 和 15 的指数均为 4，16 的指数变成 5。正好到达二的整数次幂时，尾数回到 0.5。

<a id="api-math.ldexp"></a>

`math.ldexp(m, e)`

返回 `m * (2**e)` 。这基本上是函数 `frexp()` 的反函数。负指数表示按 2 的幂缩小数值，`math.ldexp(5, -2)` 为 `1.25`。

<a id="api-math.modf"></a>

`math.modf(x)`

返回 `x` 的小数和整数部分。两个结果都带有 `x` 的符号并且是浮点数。例如，`math.modf(-2.75)` 为 `(-0.75, -2.0)`。整数部分向零截断。若需要一个数相对于下方整数的偏移量，使用 `x - math.floor(x)`。本例中偏移量为 `0.25`。

```python
import math
m, e = math.frexp(12)
print(m, e)                 # 0.75 4
print(math.ldexp(m, e))     # 12.0
print(math.floor(-1.25), int(-1.25))  # -2 -1
```

<a id="section-2"></a>

## 幂函数与对数函数

<a id="api-math.exp"></a>

`math.exp(x)`

返回 `e` 的 `x` 次幂，其中 `e` = 2.718281... 是自然对数的基数。例如，`math.exp(0)` 为 `1.0`。计算按比例连续衰减的量时，若初值为 a、时间常数为 t，则经 s 个时间单位后余量为 `a * math.exp(-s / t)`，其中 t 必须为正。

`math.exp(1000)` 引发 `ValueError`。`math.exp(-1000)` 的值太小，舍入为 `0.0`。后者不能再作为对数的参数。

<a id="api-math.log"></a>

`math.log(x[, base])`

使用一个参数，返回 *`x`* 的自然对数（底为 *`e`* ）。

使用两个参数，返回以给定的 `base` 为底的 `x` 的对数，计算为 `log(x)/log(base)`。`x` 和 `base` 均须大于零，`base` 不能为 1。例如，`math.log(8, 2)` 约为 3。

<a id="api-math.log10"></a>

`math.log10(x)`

返回 `x` 以 10 为底的对数。例如，`math.log10(0.01)` 近似为 −2。换算功率比为分贝时可用 `10 * math.log10(p / p0)`，其中两个功率都应大于零。

<a id="api-math.pow"></a>

`math.pow(x, y)`

与内置的 `**` 运算符不同， `math.pow()` 将其参数转换为 `float` 类型。使用 `**` 或内置的 `pow()` 函数来计算精确的整数幂。`math.pow(2, 3)` 得到 `8.0`，`2 ** 3` 得到整数 `8`。若 x 为负数，应将 y 取为整数值。另见内置函数 [pow](python-11-builtins.zh_CN.md#api-pow)。

<a id="api-math.sqrt"></a>

`math.sqrt(x)`

返回 `x` 的平方根。例如，`math.sqrt(2.25)` 为 `1.5`。用求根公式解一元二次方程时，应先检查判别式的符号。对于没有直接求根公式的方程，可用[二分法](python-roots.zh_CN.md)近似求解。

即使输入为完全平方数，结果仍是浮点数。对于非负整数 `n`，若要确认平方根是精确整数，可把结果转换为整数 `r` 后检查 `r*r == n`。两个分量较大时求距离的方法见[缩放计算](python-numeric.zh_CN.md#section-1)。

<a id="section-3"></a>

## 三角函数

角度输入和返回值以弧度表示。计算器其他应用中的角度单位设置对此无效。

<a id="api-math.sin"></a>

`math.sin(x)`

返回 `x` 弧度的正弦值。`math.sin(0)` 为 `0.0`。若输入为度数 d，应先将其换算为 `d * math.pi / 180`。

`math.pi` 是 π 的有限精度近似值，因而 `math.sin(math.pi)` 约为 `1.23e-16`。用整周的编号确定波形的零点，比把正弦值与零精确比较更合适。

<a id="api-math.cos"></a>

`math.cos(x)`

返回 `x` 弧度的余弦值。`math.cos(0)` 为 `1.0`。由于 `math.pi` 只是近似值，`math.cos(math.pi / 2)` 的结果可能是一个很小的非零数。

<a id="api-math.tan"></a>

`math.tan(x)`

返回 `x` 弧度的正切值。`math.tan(math.pi / 4)` 近似为 1。正切在 π/2 的奇数倍处无定义，不能用返回值的大小判断是否恰好到达这些角度。

例如，`math.tan(math.pi / 2)` 返回约 `1.63e16`。若输入来自以整度表示的角，可在换算之前用 `d % 180 == 90` 判断是否正好落在极点。

<a id="api-math.asin"></a>

`math.asin(x)`

返回以弧度为单位的 *`x`* 的反正弦值。结果范围在 `-pi/2` 到 `pi/2` 之间。

`x` 必须在 `[-1, 1]` 内。

区间两端分别返回 −π/2 和 π/2 的近似值。`math.asin(0.5)` 约为 π/6。若 `0 < x < 1`，在 `[0, π]` 内还有另一个正弦值为 `x` 的角，即 `math.pi - math.asin(x)`。

<a id="api-math.acos"></a>

`math.acos(x)`

返回以弧度为单位的 *`x`* 的反余弦值。结果范围在 `0` 到 `pi` 之间。

`x` 必须在 `[-1, 1]` 内。

对相交于同一点的两个非零向量，可把点积除以两向量的长度之积，再取反余弦求夹角。结果不会给出从第一个向量转到第二个向量的旋转方向。要保留这个方向，可用带符号的叉积分量和点积作为 `atan2` 的两个实参。

<a id="api-math.atan"></a>

`math.atan(x)`

返回以弧度为单位的 *`x`* 的反正切值。结果范围在 `-pi/2` 到 `pi/2` 之间。

对于有限实数，数学上的反正切严格介于两个端点之间。`math.atan(1)` 为 π/4 的近似值，`math.atan(-1)` 的符号相反。输入是斜率时，正方向与反方向有相同斜率。已知两个坐标分量时，使用 `atan2` 可区别这两个方向。

<a id="api-math.atan2"></a>

`math.atan2(y, x)`

以弧度为单位返回 `atan(y / x)`。结果范围在 `-pi` 到 `pi` 之间。从原点到点 `(x, y)` 的平面向量与正 X 轴形成此角度。 [`atan2()`](python-13-math.zh_CN.md#api-math.atan2) 的要点在于它已知两个输入的符号，因此它可以计算角度的正确象限。例如， `atan(1)` 和 `atan2(1, 1)` 都是 `pi/4`，但 `atan2(-1, -1)` 是 `-3*pi/4`。

```python
import math
angle = math.atan2(1, -1)
print(round(angle * 180 / math.pi))  # 135
```

| `x` | `y` | 方向角（度） |
| --- | --- | --- |
| 1 | 0 | 0 |
| 0 | 1 | 90 |
| −1 | 1 | 135 |
| −1 | −1 | −135 |
| 0 | −1 | −90 |

若显示时要求方向角非负，可先换算为度，再用 `degrees % 360` 归一化。按此约定，−90 度变成 270 度。若使用 `math.fmod` 则会保留负号。

零向量没有方向。求方向角前用 `if x or y:` 排除这一情况，避免 `math.atan2(0, 0)` 引发 `ValueError`。

下例计算从平面向量 `(a, b)` 到 `(c, d)` 的有向角。行列式 `a*d - b*c` 给出转向的符号，点积 `a*c + b*d` 区分锐角和钝角。两者含有相同的长度因子，无须分别对向量作归一化。

```python
import math

def turn(a, b, c, d):
    if (a == b == 0) or (c == d == 0):
        raise ValueError("zero vector")
    return math.atan2(a*d - b*c, a*c + b*d)

print(round(180 * turn(1, 0, -1, 1) / math.pi))  # 135
print(round(180 * turn(0, 1, 1, 0) / math.pi))   # -90
```

<a id="section-4"></a>

## 双曲函数

<a id="api-math.sinh"></a>

`math.sinh(x)`

返回 `x` 的双曲正弦值。它是奇函数，在零点取值为 0。

在原点附近，`sinh(x)` 与 `x` 很接近。用两个分别算出的指数值相减会使舍入误差相对于差值变大。计算双曲正弦时可直接调用这个函数。

<a id="api-math.cosh"></a>

`math.cosh(x)`

返回 `x` 的双曲余弦值。它是偶函数，在零点取得最小值 1。

均匀悬链线的一种写法是 `y = a * math.cosh(x / a)`，其中 `a > 0`。最低点在 `(0, a)`。以最低点作为高度零点时，改用 `a * (math.cosh(x / a) - 1)`。

<a id="api-math.tanh"></a>

`math.tanh(x)`

返回 `x` 的双曲正切值。参数的绝对值较大时，分别计算分子和分母容易超出浮点数的表示范围，可直接调用本函数。

输入绝对值适中时，可用恒等式 `cosh(x)**2 - sinh(x)**2 == 1` 检查结果。由于两个函数值都经过近似，代码在比较时使用容差。输入绝对值很大时，两项的相对差异很小，平方后再相减会损失有效数字。

```python
import math
x = 1.0
s = math.sinh(x)
c = math.cosh(x)
print(abs(c*c - s*s - 1) < 0.0001)
print(abs(math.tanh(x) - s/c) < 0.0001)
```

<a id="section-5"></a>

## 常量

<a id="api-math.pi"></a>

`math.pi`

数学常数 *π* = 3.141592...，精确到可用精度。

一整周为 `2 * math.pi` 弧度。弧度换算成度可用 `r * 180 / math.pi`，度换算成弧度可用 `d * math.pi / 180`。`math` 三角函数用弧度，`turtle` 转向函数用度。

<a id="api-math.e"></a>

`math.e`

数学常数 *`e`* = 2.718281...，精确到可用精度。

```python
import math
print(round(math.pi * 1000))  # 3142
print(round(math.e * 1000))   # 2718
```

<a id="section-6"></a>

## 定义域和错误

实数函数的定义域和浮点数的表示范围都会限制计算。例如，`exp(1000)` 在数学上有定义，其结果却大于可表示的最大有限浮点数。

| 调用 | 异常 | 原因 |
| --- | --- | --- |
| `math.log(0)` | `ValueError` | 对数真数必须大于 0 |
| `math.log(5, 1)` | `ZeroDivisionError` | 换底时除以 `log(1)` |
| `math.sqrt(-1)` | `ValueError` | 实数平方根无定义 |
| `math.asin(2)` | `ValueError` | 自变量超出闭区间 [−1, 1] |
| `math.fmod(1, 0)` | `ValueError` | 除数为零 |
| `math.pow(-1, 0.5)` | `ValueError` | 计算结果不属于实数 |

计算所得的反三角函数实参可能因舍入而略微超出定义域。若数学上已经确定输入为余弦值，先排除超出给定容差的情形，再把剩余的微小越界部分限制到边界。这样仍能辨认舍入影响和实际不可能出现的输入。

```python
import math

def angle(c, tol):
    if tol < 0 or abs(c) > 1 + tol:
        raise ValueError("cosine")
    return math.acos(max(-1, min(1, c)))

print(angle(1.000001, 0.00001))  # 0.0
```

<a id="section-7"></a>

## 示例 - 由角度计算分量

已知长度和角度，先转换为弧度，再求两个正交方向上的投影。检验时使用容差，避免直接比较两个浮点结果是否相等。

```python
import math
length = 5
theta = 30 * math.pi / 180
dx = length * math.cos(theta)
dy = length * math.sin(theta)
print(abs(dy - 2.5) < 0.0001)  # True
print(math.sqrt(dx * dx + dy * dy))
```

反向换算用 `math.atan2(dy, dx)`。若两个分量均为零，向量没有确定的方向，应由调用方单独处理。
