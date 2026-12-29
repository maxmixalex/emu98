# 用二分法求方程的实根

[CASIO Python](python.zh_CN.md) » [专题指南](python-howto.zh_CN.md) » 用二分法求方程的实根  |  [上一页](python-howto.zh_CN.md)  |  [下一页](python-sample.zh_CN.md)

## 选取区间

设函数 `f` 在闭区间上连续。若端点的函数值异号，区间中至少有一个零点。对 `x**3 - x - 2`，端点 1 和 2 的函数值分别为 −2 和 4。每一步计算中点，保留仍然夹住零点的一半区间。

## 实现

```python
def f(x):
    return x * x * x - x - 2

def bisect(f, a, b, tol):
    if a >= b or tol <= 0:
        raise ValueError("interval")
    fa, fb = f(a), f(b)
    if fa == 0:
        return a
    if fb == 0:
        return b
    if (fa < 0) == (fb < 0):
        raise ValueError("sign")
    for k in range(60):
        m = a + (b - a) / 2
        fm = f(m)
        if fm == 0 or (b - a) / 2 <= tol:
            return m
        if m == a or m == b:
            break
        if (fa < 0) == (fm < 0):
            a, fa = m, fm
        else:
            b = m
    raise ValueError("precision")

root = bisect(f, 1, 2, 0.0001)
print(root, f(root))
```

计算值接近 1.5214。比较两个布尔值可以判断符号是否相同，无需将两个函数值相乘。这样可以避免为检查符号而计算一个可能溢出的乘积。

## 解释停止条件

在精确算术中，从宽度 1 开始，二分 13 次后区间的半宽为 `1 / 16384`，已经小于给定容差。容差约束的是横坐标误差。函数在零点附近变化很快时，残差 `abs(f(root))` 可以大于该容差。

若舍入使中点等于一个端点，就无法再缩小区间。此时程序报告 `precision`。端点同号也不能证明没有根。例如 `x*x` 在 −1 和 1 之间有一个零点，而两个端点的值都是 1。
