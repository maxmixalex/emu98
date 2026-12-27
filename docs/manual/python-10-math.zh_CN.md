# 数学与随机数

## math

先执行 `import math`。三角函数使用弧度。浮点计算会舍入，比较近似值时为误差留出余量。

| 成员 | 含义或限制 |
| --- | --- |
| `math.pi`　`math.e` | 圆周率和自然对数的底 |
| `math.sqrt(x)` | 非负实数的平方根 |
| `math.exp(x)`　`math.log(x)` | 指数与自然对数。log 的实数参数须为正。 |
| `math.sin(x)`　`math.cos(x)`　`math.tan(x)` | 正弦、余弦、正切 |
| `math.floor(x)`　`math.ceil(x)` | 向下、向上取整 |

```python
import math
angle = 30 * math.pi / 180
print(abs(math.sin(angle) - 0.5) < 1e-5)
```

## random

在带有 random 模块的 ROM 上，`random.random()` 返回大于等于 0 且小于 1 的伪随机浮点数。`random.randint(a, b)` 在整数 a 至 b 之间取值，包含两个端点。用下例模拟一次掷骰。

```python
import random
print(random.randint(1, 6))
```

通过计算器的 **CATALOG** 核对本机提供的模块成员。桌面分析器认识的函数可能超出固件的实现范围。

[目录](python.zh_CN.md)　[‹ 输入、输出与异常](python-09-errors.zh_CN.md)　[casioplot 图形接口 ›](python-11-plot.zh_CN.md)
