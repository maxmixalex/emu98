# 4. 组织数据

[CASIO Python](python.zh_CN.md) » [Python 教程](python-tutorial.zh_CN.md) » 4. 组织数据  |  [上一页](python-decisions.zh_CN.md)  |  [下一页](python-functions.zh_CN.md)

## 4.1. 列表与元组

一行记录由编号和时长组成。用元组保存一行，用列表保存按采集次序排列的所有行。`append` 修改列表，`for` 在每轮将一行拆成两个值。

```python
rows = [(1, 1010), (2, 945), (3, 1020)]
rows.append((4, 970))
times = [ms for run, ms in rows if ms >= 950]
print(rows[-1])
print(times)
```

结果为 `(4, 970)` 与 `[1010, 1020, 970]`。推导式创建一个新列表。若要按时长排序并保留采集顺序，用 `sorted(times)`。调用 `times.sort()` 则直接改变原列表。

## 4.2. 按键累计频数

按 100 毫秒为一组计数。字典的键是该组起点，值是出现次数。`get` 的第二个实参是首次遇到该键时使用的起始值。

```python
counts = {}
for ms in [1010, 945, 1020, 970, 1000]:
    start = ms // 100 * 100
    counts[start] = counts.get(start, 0) + 1
for start in sorted(counts):
    print(start, counts[start])
```

先输出 `900 2`，再输出 `1000 3`。遍历字典会得到键。显式排序可以固定组的显示顺序。

## 4.3. 练习

将组宽改成 50。检查 950 和 1 000 分属哪两组。再试空列表，决定是否需要为没有观测值的组输出零。
