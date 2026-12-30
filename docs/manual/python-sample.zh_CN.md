# 逐项计算均值和方差

<a id="section-1"></a>

## 要保存的量

按顺序读取数值，无法预先确定样本个数时，可以只保存计数 `n`、当前均值 `mean` 和相对于当前均值的离差平方和 `m2`。新值 `x` 到达时，先取它与旧均值的差 `delta`。新均值向该点移动 `delta / n`，其中 `n` 已包含新值。

```python
def stats(values):
    n = 0
    mean = 0.0
    m2 = 0.0
    for x in values:
        n += 1
        delta = x - mean
        mean += delta / n
        m2 += delta * (x - mean)
    if n < 2:
        raise ValueError("need 2 values")
    return mean, m2 / (n - 1)

print(stats([2, 4, 6, 8]))
print(stats(3 for i in range(5)))
```

离差平方和的更新式中，`delta` 使用旧均值，`x - mean` 使用新均值。交换更新顺序会改变结果。`return` 使用 `n - 1` 作分母，得到样本方差。需要计算整个总体的方差时，分母用 `n`，并把样本个数的下限改为 1。

设原均值为 `a`，新均值为 `b`。前 `n - 1` 项相对于 `a` 的离差之和为零。把中心改为 `b` 后，原有各项的离差平方和增加 `(n - 1) * (b - a)**2`。新观测值再贡献 `(x - b)**2`。精确算术下有 `b - a == (x - a) / n`，两部分相加便得到增量 `(x - a) * (x - b)`。

当读数集中在一个较大的基准值附近时，这种写法避免了两个很接近的大数直接相减。保留这三个状态量也就无须第二次遍历输入。

<a id="section-2"></a>

## 从一组观测到两组观测

第一组均值为 5。四项离差的平方为 9、1、1、9，样本方差为 20/3。第二组的值全部相同，方差为零。只有一个读数时也能求出均值，但 `n - 1` 为零，样本方差没有定义。

| `x` | `n` | `delta` | `mean` | `m2` |
| --- | --- | --- | --- | --- |
| 2 | 1 | 2 | 2 | 0 |
| 4 | 2 | 2 | 3 | 2 |
| 6 | 3 | 3 | 4 | 8 |
| 8 | 4 | 4 | 5 | 20 |

读入第一项时，新均值等于该项，`m2` 的增量为零。读入第四项时，旧均值为 4，新均值为 5，增量为 `4 * 3`。给每个输入都加上 100，均值也增加 100，而各个离差保持不变。若每项都乘以 10，离差也乘以 10，方差因而乘以 100。

分两天测量时，可以分别保存每天的 `(n, mean, m2)`，然后合并两个非空样本。第一天读到 2 和 4，均值为 3，离差平方和为 2。第二天读到 6 和 8，均值为 7，离差平方和也是 2。直接相加只得到 4，遗漏了两天的均值各自偏离总均值所贡献的 16。

```python
def merge(a, b):
    n, x, u = a
    m, y, v = b
    delta = y - x
    mean = x + delta * m / (n + m)
    m2 = u + v + delta * delta * n * m / (n + m)
    return n + m, mean, m2

n, mean, m2 = merge((2, 3, 2), (2, 7, 2))
print(n, mean, m2)  # 4 5.0 20.0
print(m2 / (n - 1))
```

第一组的中心移了 `delta * m / (n + m)`，第二组的中心向相反方向移了 `delta * n / (n + m)`。把这两个位移分别平方、乘以各自的样本量再相加，正好得到程序中 `u + v` 右侧的校正项。第二组只有一个数时，这个公式便退化为逐项更新公式。

<a id="section-3"></a>

## 接收一次性输入

`input` 每次取得一行文本。以空行表示输入结束，便可以先开始观测，读完最后一个数后直接按 [[key:EXE]]。下面这个完整程序把输入过程写成生成器，使计算方差的函数既能处理键盘输入，也能处理列表。

```python
def readings():
    while True:
        line = input("x? ")
        if line == "":
            return
        try:
            x = float(line)
        except ValueError:
            print("Number?")
            continue
        yield x

def stats(values):
    n = 0
    mean = 0.0
    m2 = 0.0
    for x in values:
        n += 1
        delta = x - mean
        mean += delta / n
        m2 += delta * (x - mean)
    if n < 2:
        raise ValueError("need 2 values")
    return mean, m2 / (n - 1)

try:
    print(stats(readings()))
except ValueError:
    print("Need 2 values")
```

键入 `12`、`14`，再输入空行，显示 `(13.0, 2.0)`。输入 `0` 表示测得零，也计入样本。格式有误的行在 `readings` 内处理，执行 `continue` 后立即回到输入处，`stats` 的计数保持不变。样本不足两个时，`stats` 把异常交给最外层调用者处理。
