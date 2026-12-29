# 4. 组织数据

<a id="section-1"></a>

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

列表下标标记位置，实验编号标记一次测量。按用时排序会改变记录所在的位置。将编号与读数放在同一个元组内，排序后仍能找到用时最长的那次实验。

```python
rows = [(1, 1010), (2, 945), (3, 1020), (4, 970)]
ordered = sorted(rows, key=lambda row: row[1])
run, ms = ordered[-1]
print(run, ms)
print(rows[0], ordered[0])
```

比较时，键函数取出第二个字段。排序结果的最后一项仍是完整的 `(3, 1020)`。如果只需要这条记录，`max(rows, key=lambda row: row[1])` 遍历一次即可，无需创建排序列表。输入可能为空时，先用 `if rows:` 判断是否有记录。

**保留被剔除的记录**　第一段程序的 `ms >= 950` 只检查下限。要应用[前一例的两端条件](python-decisions.zh_CN.md#section-1)，可以把完整记录分成两个列表。保留编号，稍后还可以定位哪次读数需要复查。

```text
>>> rows = [(1, 1010), (2, 945), (3, 1020), (4, 970)]
>>> good = [r for r in rows if 950 <= r[1] <= 1050]
>>> bad = [r for r in rows if not 950 <= r[1] <= 1050]
>>> bad
[(2, 945)]
>>> len(good) + len(bad) == len(rows)
True
```

`r` 是整行，`r[1]` 才是时长。在两处条件之前都保留 `r`，于是两份结果中的每一项仍有两个字段。把 `(5, 1090)` 追加到 `rows` 后重新构造这两个列表，`bad` 会多出第 5 号记录。只追加到 `rows` 并不会自动更新先前已经求出的列表。

<a id="section-2"></a>

## 4.2. 用字典统计各组频数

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

如果一组里还要保留各次测量的编号，可以给每个键关联一个列表。`groups.setdefault(start, [])` 在第一次遇到这个键时创建对应条目，随后每次都返回同一列表。再调用 `append(run)` 就能保留该组的采集顺序。

```text
>>> groups = {}
>>> groups.setdefault(1000, []).append(1)
>>> groups.setdefault(900, []).append(2)
>>> groups.setdefault(1000, []).append(3)
>>> groups[1000]
[1, 3]
>>> len(groups[900])
1
```

<a id="section-3"></a>

## 4.3. 练习

将组宽改成 50。检查 950 和 1 000 分属哪两组。再试空列表，决定是否需要为没有观测值的组输出零。

```python
width = 50
data = [949, 950, 999, 1000, 1049, 1050]
groups = {}
for ms in data:
    lo = ms // width * width
    groups[lo] = groups.get(lo, 0) + 1
for lo in range(900, 1150, width):
    print(lo, groups.get(lo, 0))
print(sum(groups.values()) == len(data))
```

五组的计数依次为 `1 2 2 1 0`。读数 1050 落在新的一组。字典中没有键 `1100`，显示时仍列出最后一组。遍历固定范围便于逐行比较不同实验，遍历 `sorted(groups)` 则只列出有读数的组。若显示范围过小，即使最后的总数检查成功，也可能漏掉某一组。
