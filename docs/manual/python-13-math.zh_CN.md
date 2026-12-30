# 数学函数 math

本模块提供实数数学函数和常量。先执行 `import math`。实数定义域以外的参数可能引发 `ValueError`，例如 `math.sqrt(-1)` 和 `math.log(0)`。以下函数均按位置接收参数。原厂解释器可用的模块见[模块索引](python-modules.zh_CN.md)。

| 分类 | 条目 |
| --- | --- |
| 数论与表示 | [ceil](python-13-math.zh_CN.md#api-math.ceil) · [floor](python-13-math.zh_CN.md#api-math.floor) · [fabs](python-13-math.zh_CN.md#api-math.fabs) · [fmod](python-13-math.zh_CN.md#api-math.fmod) · [frexp](python-13-math.zh_CN.md#api-math.frexp) · [ldexp](python-13-math.zh_CN.md#api-math.ldexp) · [modf](python-13-math.zh_CN.md#api-math.modf) |
| 幂函数与对数函数 | [exp](python-13-math.zh_CN.md#api-math.exp) · [log](python-13-math.zh_CN.md#api-math.log) · [log10](python-13-math.zh_CN.md#api-math.log10) · [pow](python-13-math.zh_CN.md#api-math.pow) · [sqrt](python-13-math.zh_CN.md#api-math.sqrt) |
| 三角函数 | [sin](python-13-math.zh_CN.md#api-math.sin) · [cos](python-13-math.zh_CN.md#api-math.cos) · [tan](python-13-math.zh_CN.md#api-math.tan) · [asin](python-13-math.zh_CN.md#api-math.asin) · [acos](python-13-math.zh_CN.md#api-math.acos) · [atan](python-13-math.zh_CN.md#api-math.atan) · [atan2](python-13-math.zh_CN.md#api-math.atan2) |
| 双曲函数 | [sinh](python-13-math.zh_CN.md#api-math.sinh) · [cosh](python-13-math.zh_CN.md#api-math.cosh) · [tanh](python-13-math.zh_CN.md#api-math.tanh) |
| 常量 | [pi](python-13-math.zh_CN.md#api-math.pi) · [e](python-13-math.zh_CN.md#api-math.e) |

<a id="section-1"></a>

## 数论与表示

<a id="api-math.ceil"></a>

`math.ceil(x)`

返回大于或等于 x 的最小整数。例如，`math.ceil(2.25)` 为 `3`，`math.ceil(-2.25)` 为 `-2`。每行放 8 个数时，`math.ceil(n / 8)` 给出容纳 n 个数所需的行数。

<a id="api-math.floor"></a>

`math.floor(x)`

返回小于或等于 x 的最大整数。负数向下取整与向零截断不同。例如，`math.floor(-2.25)` 为 `-3`，而 [int](python-11-builtins.zh_CN.md#api-int) 将同一数值截断为 `-2`。若 x 已是整数，向上和向下取整得到相同的值。

<a id="api-math.fabs"></a>

`math.fabs(x)`

以浮点数返回 x 的绝对值。例如，`math.fabs(-3)` 为 `3.0`。若希望对整数运算并保留整数结果，使用内置函数 [abs](python-11-builtins.zh_CN.md#api-abs)。

<a id="api-math.fmod"></a>

`math.fmod(x, y)`

返回 x 除以 y 的浮点余数。非零结果与 x 同号。`%` 的非零结果与 y 同号。除数不得为零。下面将负角度换算到一周之内。若要求结果落在 `[0, 360)`，用正数 360 作 `%` 的除数。

```python
import math
print(math.fmod(-370, 360))  # -10.0
print(-370 % 360)            # 350
```

<a id="api-math.frexp"></a>

`math.frexp(x)`

返回 `(m, e)`，使 `x == m * 2**e`。x 非零时，m 的绝对值在 [0.5, 1) 内。m 为浮点数，e 为整数。例如，`math.frexp(-6)` 得到 `(-0.75, 3)`。

输入为零时返回 `(0.0, 0)`。指数表示二进制尺度，与小数位数无关。例如 8 和 15 的指数均为 4，16 的指数变成 5。正好到达二的整数次幂时，尾数回到 0.5。

<a id="api-math.ldexp"></a>

`math.ldexp(m, e)`

返回 `m * 2**e`，e 为整数。与 `frexp` 互逆。负指数表示按 2 的幂缩小数值，`math.ldexp(5, -2)` 为 `1.25`。

<a id="api-math.modf"></a>

`math.modf(x)`

按小数部分、整数部分的顺序返回两个浮点数，符号与 x 相同。例如，`math.modf(-2.75)` 为 `(-0.75, -2.0)`。整数部分向零截断。若需要点在单位区间内相对于左端点的位置，改用 `x - math.floor(x)`，此时结果为 `0.25`。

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

返回以自然常数 e 为底、x 为指数的幂。例如，`math.exp(0)` 为 `1.0`。计算按比例连续衰减的量时，若初值为 a、时间常数为 t，则经 s 个时间单位后余量为 `a * math.exp(-s / t)`，其中 t 必须为正。

OS 3.50 对 `math.exp(1000)` 引发 `ValueError`。`math.exp(-1000)` 的值太小，舍入为 `0.0`。后者不能再作为对数的参数。

<a id="api-math.log"></a>

`math.log(x[, base])`

返回正数 x 的自然对数。指定 base 时返回以 base 为底的对数。底数必须为正且不为 1。例如，`math.log(8, 2)` 近似为 3。用 `math.log(x) / math.log(base)` 可得同一数学结果。方括号表示可省略第二个参数。

<a id="api-math.log10"></a>

`math.log10(x)`

返回正数 x 以 10 为底的对数。例如，`math.log10(0.01)` 近似为 −2。换算功率比为分贝时可用 `10 * math.log10(p / p0)`，其中两个功率都应大于零。

<a id="api-math.pow"></a>

`math.pow(x, y)`

以浮点数计算 x 的 y 次幂。整型乘幂可用 `**`。`math.pow(2, 3)` 得到 `8.0`，`2 ** 3` 得到整数 `8`。若 x 为负数，应将 y 取为整数值。另见内置函数 [pow](python-11-builtins.zh_CN.md#api-pow)。

<a id="api-math.sqrt"></a>

`math.sqrt(x)`

返回非负数 x 的非负平方根。例如，`math.sqrt(2.25)` 为 `1.5`。用求根公式解一元二次方程时，应先检查判别式的符号。对于没有直接求根公式的方程，可用[二分法](python-roots.zh_CN.md)近似求解。

即使输入为完全平方数，结果仍是浮点数。对于非负整数 `n`，若要确认平方根是精确整数，可把结果转换为整数 `r` 后检查 `r*r == n`。两个分量较大时求距离的方法见[缩放计算](python-numeric.zh_CN.md#section-1)。

<a id="section-3"></a>

## 三角函数

角度输入和返回值以弧度表示。计算器其他应用中的角度单位设置对此无效。

<a id="api-math.sin"></a>

`math.sin(x)`

返回 x 的正弦。`math.sin(0)` 为 `0.0`。若输入为度数 d，应先将其换算为 `d * math.pi / 180`。

`math.pi` 是 π 的有限精度近似值，因而 `math.sin(math.pi)` 在 fx-9860GIII OS 3.50 上约为 `1.23e-16`。用整周的编号确定波形的零点，比把正弦值与零精确比较更合适。

<a id="api-math.cos"></a>

`math.cos(x)`

返回 x 的余弦。`math.cos(0)` 为 `1.0`。由于 `math.pi` 只是近似值，`math.cos(math.pi / 2)` 的结果可能是一个很小的非零数。

<a id="api-math.tan"></a>

`math.tan(x)`

返回 x 的正切。`math.tan(math.pi / 4)` 近似为 1。正切在 π/2 的奇数倍处无定义，不能用返回值的大小判断是否恰好到达这些角度。

例如，在 fx-9860GIII OS 3.50 上，`math.tan(math.pi / 2)` 返回约 `1.63e16`。若输入来自以整度表示的角，可在换算之前用 `d % 180 == 90` 判断是否正好落在极点。

<a id="api-math.asin"></a>

`math.asin(x)`

返回 [−π/2, π/2] 内的反正弦。x 必须在 [−1, 1] 内。

区间两端分别返回 −π/2 和 π/2 的近似值。`math.asin(0.5)` 约为 π/6。若所求角限制在 `[0, π]`，同一个正弦值通常还有另一个解 `math.pi - math.asin(x)`。

<a id="api-math.acos"></a>

`math.acos(x)`

返回 [0, π] 内的反余弦。x 必须在 [−1, 1] 内。

对相交于同一点的两个非零向量，可把点积除以两向量的长度之积，再取反余弦求夹角。结果不会给出从第一个向量转到第二个向量的旋转方向。要保留这个方向，可用带符号的叉积分量和点积作为 `atan2` 的两个实参。

<a id="api-math.atan"></a>

`math.atan(x)`

返回 [−π/2, π/2] 内的反正切。

对于有限实数，数学上的反正切严格介于两个端点之间。`math.atan(1)` 为 π/4 的近似值，`math.atan(-1)` 的符号相反。输入是斜率时，正方向与反方向有相同斜率。已知两个坐标分量时，使用 `atan2` 可区别这两个方向。

<a id="api-math.atan2"></a>

`math.atan2(y, x)`

返回从 x 轴正方向到向量 (x, y) 的有向角。两个参数的符号共同决定象限。纵坐标在前。`math.atan2(1, 0)` 近似为 π/2，横坐标为零时无需先求斜率。点 `(1, 1)` 和 `(-1, -1)` 的斜率相同，有向角却相差 π。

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

两个参数均为零时，方向没有定义。Graph 35+E II 和 fx-9860GIII 的 OS 3.50 对 `math.atan2(0, 0)` 引发 `ValueError`。求向量方向前可以先用 `if x or y:` 排除零向量。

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

返回双曲正弦，其定义为 `(exp(x) - exp(-x)) / 2`。它是奇函数，在零点取值为 0。

在原点附近，`sinh(x)` 与 `x` 很接近。用两个分别算出的指数值相减会使舍入误差相对于差值变大。计算双曲正弦时可直接调用这个函数。

<a id="api-math.cosh"></a>

`math.cosh(x)`

返回双曲余弦，其定义为 `(exp(x) + exp(-x)) / 2`。它是偶函数，在零点取得最小值 1。

均匀悬链线的一种写法是 `y = a * math.cosh(x / a)`，其中 `a > 0`。最低点在 `(0, a)`。以最低点作为高度零点时，改用 `a * (math.cosh(x / a) - 1)`。

<a id="api-math.tanh"></a>

`math.tanh(x)`

返回双曲正切，即双曲正弦与双曲余弦之比。参数的绝对值较大时，分别计算分子和分母容易超出浮点数的表示范围，可直接调用本函数。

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

圆周率 π 的浮点近似值。

一整周为 `2 * math.pi` 弧度。弧度换算成度可用 `r * 180 / math.pi`，度换算成弧度可用 `d * math.pi / 180`。`math` 三角函数用弧度，Graph 35+E II 的 `turtle` 转向函数用度。

<a id="api-math.e"></a>

`math.e`

自然对数底 e 的浮点近似值。这两个常量都是数值，使用时不加圆括号。

```python
import math
print(round(math.pi * 1000))  # 3142
print(round(math.e * 1000))   # 2718
```

<a id="section-6"></a>

## 定义域和错误

下表给出 fx-9860GIII 3.50 上的实际结果。运算的数学定义域与返回值的浮点表示范围是两个不同的限制。先检查自变量是否落在定义域内，再决定如何处理结果的大小。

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

## 由角度计算分量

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
