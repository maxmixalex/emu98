# 6. 数据结构

一个列表可以按顺序保存采集到的数。若每个数还要附上姓名、时间或地点，单靠下标就很难记住这些关系。Python 提供了几种不同的容器，选择的依据往往是程序最常问的那个问题，比如“最后一次记录是什么”“三号站今天的最高温度是多少”或“哪些站点在两天内都有记录”。

<a id="section-1"></a>

## 6.1. 把列表用作栈

有些计算每次只用到最近得到的结果。用逆波兰记法写出 `(4 + 5) * 3` 就是 `4 5 + 3 *`。从左到右读，遇到数字就暂存，遇到运算符就取出最近的两个数字，算完后把结果放回去。这种后进先出的结构叫做栈。

```python
stack = []
for token in "4 5 + 3 *".split():
    if token in ("+", "*"):
        b = stack.pop()
        a = stack.pop()
        if token == "+":
            stack.append(a + b)
        else:
            stack.append(a * b)
    else:
        stack.append(int(token))
print(stack.pop())
```

`append` 把元素加在末尾，`pop` 从末尾移走一项并返回它。执行加法后栈里只剩下 9，读入 3 后栈是 `[9, 3]`，执行乘法后又只剩一项 27。扩充减法或除法时要注意取出次序，先出来的 `b` 位于运算符的右边。

<a id="section-2"></a>

## 6.2. 元组、解包和推导式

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

**保留被剔除的记录**　第一段程序的 `ms >= 950` 只检查下限。要应用[上下界条件](python-decisions.zh_CN.md#section-5)，可以把完整记录分成两个列表。保留编号，稍后还可以定位哪次读数需要复查。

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

<a id="section-3"></a>

## 6.3. 用字典组织数据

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

字典按键查找，列表按位置查找。`groups[900]` 访问组号 900，字典里无须有 901 项。若要同时遍历组号和各组的内容，可以用 `for start, runs in groups.items():`。需要固定顺序时，先对键排序再用键取值。

<a id="section-4"></a>

## 6.4. 集合和成员关系

有时只在乎一个名称出现过没有。集合保存各不相同的元素，支持并集、交集和差集。空集合要写成 `set()`，因为 `{}` 已经用来表示空字典。

```python
monday = {"Bay", "Hill", "Town"}
tuesday = {"Bay", "Town", "Farm"}
print(sorted(monday & tuesday))
print(sorted(monday - tuesday))
print("Hill" in tuesday)
```

两天都报告的站点是 Bay 和 Town。Hill 只在周一出现。这里的 `sorted` 把结果变成按名称排列的列表，集合本身没有“第一项”。若要按时间统计每个站点报了多少次，就得保留原始记录，因为同一名称在集合中只出现一次。

<a id="section-5"></a>

## 6.5. 嵌套列表

表示表格时，外层列表的一项可以是一整行。下面的推导式每轮都构造一个新行。将 `table[1][2]` 赋为 7 只改变第二行第三列。

```python
table = [[0] * 3 for i in range(2)]
table[1][2] = 7
print(table)
columns = [[row[j] for row in table] for j in range(3)]
print(columns)
```

第二个推导式的外层按列号取值，内层从每行取出相应的一项。于是 `columns[2]` 是 `[0, 7]`。若一开始写成 `[[0] * 3] * 2`，两个位置会引用同一行，给一个单元格赋值时另一个位置也会看到变化。
