# 数学函数 math

[CASIO Python](python.zh_CN.md) » [库参考](python-library.zh_CN.md) » [数值与随机数](python-numeric.zh_CN.md) » 数学函数 math  |  [上一页](python-numeric.zh_CN.md)  |  [下一页](python-13-random.zh_CN.md)

本模块提供实数数学函数和常量。先执行 `import math`。实数定义域以外的参数可能引发 `ValueError`，例如 `math.sqrt(-1)` 和 `math.log(0)`。

## 数论与表示

`math.ceil(x)`

返回大于或等于 x 的最小整数。

`math.floor(x)`

返回小于或等于 x 的最大整数。负数向下取整与向零截断不同。

`math.fabs(x)`

以浮点数返回 x 的绝对值。

`math.fmod(x, y)`

返回 x 除以 y 的浮点余数。非零结果与 x 同号。`%` 的非零结果与 y 同号。

`math.frexp(x)`

返回 `(m, e)`，使 `x == m * 2**e`。x 非零时，m 的绝对值在 [0.5, 1) 内。

`math.ldexp(m, e)`

返回 `m * 2**e`，e 为整数。与 `frexp` 互逆。

`math.modf(x)`

按小数部分、整数部分的顺序返回两个浮点数，符号与 x 相同。

```python
import math
m, e = math.frexp(12)
print(m, e)                 # 0.75 4
print(math.ldexp(m, e))     # 12.0
print(math.floor(-1.25), int(-1.25))  # -2 -1
```

## 幂函数与对数函数

`math.exp(x)`

返回以自然常数 e 为底、x 为指数的幂。

`math.log(x[, base])`

返回正数 x 的自然对数。指定 base 时返回以 base 为底的对数。底数必须为正且不为 1。

`math.log10(x)`

返回正数 x 以 10 为底的对数。

`math.pow(x, y)`

以浮点数计算 x 的 y 次幂。整型乘幂可用 `**`。

`math.sqrt(x)`

返回非负数 x 的非负平方根。

## 三角函数

角度输入和返回值以弧度表示。计算器其他应用中的角度单位设置对此无效。

`math.sin(x)`

`math.cos(x)`

`math.tan(x)`

分别返回 x 的正弦、余弦和正切。

`math.asin(x)`

返回 [−π/2, π/2] 内的反正弦。x 必须在 [−1, 1] 内。

`math.acos(x)`

返回 [0, π] 内的反余弦。x 必须在 [−1, 1] 内。

`math.atan(x)`

返回 [−π/2, π/2] 内的反正切。

`math.atan2(y, x)`

返回从 x 轴正方向到向量 (x, y) 的有向角。两个参数的符号共同决定象限。

```python
import math
angle = math.atan2(1, -1)
print(round(angle * 180 / math.pi))  # 135
```

## 双曲函数

`math.sinh(x)`

`math.cosh(x)`

`math.tanh(x)`

分别返回 x 的双曲正弦、双曲余弦和双曲正切。

## 常量

`math.pi`

圆周率 π 的浮点近似值。

`math.e`

自然对数底 e 的浮点近似值。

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
