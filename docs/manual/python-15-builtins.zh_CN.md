# 内置函数

内置名称可以直接调用。将同名变量绑定到其他值后，当前作用域优先使用该变量。各固件支持的可选参数可能不同。

## int

`int(x) → int`　`int(text, base) → int`

浮点数向零截断。字符串按指定进制解析，默认十进制。`int(-2.9)` 得 −2，`int("1f", 16)` 得 31。格式无效时引发 ValueError。

| 调用 | 结果 |
| --- | --- |
| `float("1e-3")` | 近似表示 0.001 的浮点数 |
| `str(12)` | 字符串 `"12"`，可与其他文本拼接 |
| `bool(x)` | 按条件测试规则返回 True 或 False |
| `ord("A")`　`chr(65)` | 字符编码 65 与对应字符 A |
| `type(x)` | 对象的运行时类型 |

## range

`range(stop)`　`range(start, stop[, step])`

返回可迭代的整数范围，默认从 0 开始，步长为 1，终点不包含在内。负步长时只生成大于 stop 的值。步长为 0 引发 ValueError。直接迭代可避免创建整个列表。

```python
print(list(range(5, 0, -2)))  # [5, 3, 1]
print(list(range(5, 0)))      # []
```

## 归约和迭代

| 调用 | 返回值与边界 |
| --- | --- |
| `len(s)` | 项数。无长度的迭代器不能直接求长度。 |
| `sum(seq)` | 数值之和，空序列返回 0 |
| `min(seq)`　`max(seq)` | 最小、最大项。空序列且未提供默认值时引发 ValueError。 |
| `all(seq)`　`any(seq)` | 所有项为真、存在真值。空序列分别为 True 和 False。 |
| `enumerate(seq)` | 迭代产生从 0 开始的序号和对应项 |
| `zip(a,b)` | 配对迭代，最短输入耗尽时结束 |
| `iter(seq)`　`next(it)` | 获取迭代器、取下一项。耗尽后 next 引发 StopIteration。 |

```python
total = 0
for weight, score in zip([1, 2], [4, 7]):
    total += weight * score
print(total)  # 18
```

[返回语言参考](python.zh_CN.md)
