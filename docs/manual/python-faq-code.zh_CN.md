# 编程问题

<a id="section-1"></a>

## 为什么 input 得到的 12 加 3 会出错？

`input` 返回文本。`"12" + "3"` 会拼成 `"123"`，`"12" + 3` 则引发 `TypeError`。要做加法，应先用 `int` 或 `float` 转换。格式错误会引发 `ValueError`。参见[输入检查](python-decisions.zh_CN.md#section-2)。

用 `repr(text)` 可辨认首尾空格和引号。若允许输入小数，`float("12.5") + 3` 得到 15.5。使用 `int(float(text))` 会在相加前截去小数部分。应先确定小数部分是否有意义，再选择转换方式。

<a id="section-2"></a>

## 为什么改一个单元格会改动整列？

`[[0] * 3] * 2` 中的两行引用同一列表。用 `[[0] * 3 for i in range(2)]` 可以分别创建两行。浅复制外层列表仍会保留原有的行引用。见[容器与引用](python-03-collections.zh_CN.md#section-3)。

```python
a = [[0, 0]] * 2
b = [row[:] for row in a]
print(a[0] is a[1])  # True
print(b[0] is b[1])  # False
b[0][1] = 7
print(b)              # [[0, 7], [0, 0]]
```

检查行对象是否相同，可以在改动任何单元之前发现问题。事后分别复制每一行，只能把各行的当前状态分开。若某次修改已同时反映在两行中，副本仍保留该修改。

<a id="section-3"></a>

## 为什么排序后变量变成 None？

`a.sort()` 原地修改列表并返回 `None`。`a = a.sort()` 接着把 `a` 绑定到该返回值。要保留原列表，使用 `b = sorted(a)`。同类情况也会出现在 `append` 和 `reverse` 上。

如果还有其他名称指向列表，仍可通过它取得排好序的数据。否则需要重新执行生成列表的计算。检查方法的行为时，可用不同名称分别保存返回值和被修改的对象。

```python
values = [3, 1, 2]
result = values.sort()
print(result)  # None
print(values)  # [1, 2, 3]
```

<a id="section-4"></a>

## 为什么同一个迭代器第二次没有值？

`sum`、`list` 和 `for` 都会从当前位置消费迭代器。遍历结束后，再次读取从末尾开始。需要重复使用数据时，把第一次遍历得到的结果保存为列表，或重新调用产生迭代器的函数。

即使只做一次判断，也可能消耗一部分输入。`any` 遇到首个真值就能确定结果。下例中，`sum` 只能看到最后的 6。

```python
stream = iter([0, 4, 6])
print(any(stream))  # True
print(sum(stream))  # 6
print(list(stream)) # []
```

<a id="section-5"></a>

## 为什么默认参数会保留上一次调用的内容？

函数定义时计算默认值。若默认对象是列表，向它追加元素会影响以后的调用。需要独立对象时，默认值用 `None`，进入函数后再创建列表。详见[默认值与可变参数](python-08-functions.zh_CN.md#section-5)。

函数若允许调用方传入待修改的列表，就要区分 `None` 和显式给出的空列表。简写 `items = items or []` 会把调用方的空列表换成新对象，调用方就看不到后续更新。

```python
def record(x, items=None):
    if items is None:
        items = []
    items.append(x)
    return items

a = []
record(1, a)
print(a, record(2))  # [1] [2]
```

<a id="section-6"></a>

## 为什么小数计算结果与预期稍有差异？

二进制浮点数无法精确表示所有十进制小数。若两个量的单位和尺度已知，可按任务要求给出绝对容差，然后检查 `abs(a - b) <= tol`。金额一类具有固定最小单位的数据可以先用整数存储。

容差应与问题的单位对应。例如，以毫秒为最小单位测量周期时，0.0005 秒是半个测量单位。若数值跨越多个数量级，可结合相对容差与绝对容差进行比较。接近零时，绝对容差仍能起作用。

```python
def close(a, b, rel, tol):
    scale = max(abs(a), abs(b))
    return abs(a - b) <= max(tol, rel * scale)

print(close(0.0004, 0, 0.001, 0.0005))  # True
print(close(1001, 1000, 0.001, 0.0005)) # True
```
