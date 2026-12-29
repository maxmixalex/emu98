# 逐项计算均值和方差

[CASIO Python](python.zh_CN.md) » [专题指南](python-howto.zh_CN.md) » 逐项计算均值和方差  |  [上一页](python-roots.zh_CN.md)  |  [下一页](python-transform.zh_CN.md)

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

## 检验程序

第一组均值为 5。四项偏差的平方为 9、1、1、9，样本方差为 20/3。第二组的值全部相同，方差为零。再传入只含一个数的列表，确认程序能报告输入不足。

## 接收一次性输入

程序只遍历 `values` 一次。第二次调用传入生成器表达式，循环每次取一个值。把表达式改成 `float(input("x? ")) for i in range(5)`，即可依次输入五个数。生成器被耗尽后不能直接传给下一次计算。
