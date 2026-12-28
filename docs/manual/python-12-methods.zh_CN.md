# 内置类型

[CASIO Python](python.zh_CN.md) » 内置类型　|　[上一页](python-11-builtins.zh_CN.md)　|　[下一页](python-12-types-exceptions.zh_CN.md)

## 逻辑值检测

`None`、`False`、数值零以及空的标准容器为假。非空容器为真，即使所有元素本身都为假。`bool([0])` 因此为 `True`。逻辑运算的返回值见[表达式](python-05-expressions.zh_CN.md)。

## 序列类型

对列表、元组、字符串和字节串，`s[i]` 取得一项，`s[i:j]` 取得从 i 到 j 之前的子序列。切片边界会截到有效范围，单项下标越界则引发 `IndexError`。`+` 拼接同类序列，`*` 按整数次数重复。

切片操作由序列类型实现。以下各列均以长度为 4 的序列为例。

| 类型 | `s[1:3]` | `s[::-1]` | `s[::2]` |
| --- | --- | --- | --- |
| `[0, 1, 2, 3]` | `[1, 2]` | `[3, 2, 1, 0]` | `[0, 2]` |
| `"abcd"` | `"bc"` | `NotImplementedError` | `NotImplementedError` |
| `b"abcd"` | `b"bc"` | `NotImplementedError` | `NotImplementedError` |
| `(0, 1, 2, 3)` | `(1, 2)` | `NotImplementedError` | `NotImplementedError` |

`s.count(x)`

返回列表或元组中等于 x 的项数。

`s.index(x)`

返回第一项等于 x 的下标。找不到时引发 `ValueError`。

## 列表

`list.append(x)`

将 x 作为一项追加。

`list.extend(iterable)`

按迭代顺序逐项追加。

`list.insert(i, x)`

在下标 i 之前插入 x。

`list.remove(x)`

移除第一个等于 x 的元素。找不到时引发 `ValueError`。

`list.pop([i])`

移除并返回下标 i 的项。默认移除末项。空列表或无效下标引发 `IndexError`。

`list.clear()`

移除所有元素。引用同一列表的其他名称也会看到空列表。

`list.copy()`

返回浅副本，等价于 `a[:]`。

`list.reverse()`

就地反转元素顺序，返回 `None`。

`list.sort(key=None, reverse=False)`

就地排序，返回 `None`。若要保留原列表，请使用 [sorted](python-11-builtins.zh_CN.md)。

```python
a = [3, 1]
a.append([2, 4])
print(a.pop())  # [2, 4]
a.extend([2, 4])
a.sort()
print(a)        # [1, 2, 3, 4]
```

## 映射类型

字典把可哈希的键映射到值。`d[k]` 在缺键时引发 `KeyError`。迭代字典得到它的键。

`dict.get(key[, default])`

返回关联的值。缺键时返回 default 或 `None`，保留字典不变。

`dict.setdefault(key[, default])`

缺键时先插入默认值。返回键所关联的值。

`dict.pop(key[, default])`

移除并返回对应值。缺键且未指定默认值时引发 `KeyError`。

`dict.popitem()`

移除并返回一对键和值。空字典引发 `KeyError`。

`dict.keys()`

`dict.values()`

`dict.items()`

分别返回键、值和键值对的视图。遍历期间不要增删键。

`dict.fromkeys(iterable[, value])`

创建以各输入项为键的新字典。各键引用相同的 value。

`dict.update(other)`

写入其他映射或键值对序列的各项，覆盖同名键。

`dict.copy()`

`dict.clear()`

分别返回浅副本和移除所有项。

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
print(counts["a"])  # 2
```

## 集合类型

`set.add(x)`

`set.discard(x)`

`set.remove(x)`

`add` 插入元素。`discard` 和 `remove` 删除元素，只有后者在缺少 x 时引发 `KeyError`。

`set.pop()`

移除并返回任一元素。空集合引发 `KeyError`。

`set.isdisjoint(other)`

`set.issubset(other)`

`set.issuperset(other)`

分别检测交集是否为空、本集合是否为子集、是否为超集。

`set.union(other)`

`set.intersection(other)`

`set.difference(other)`

`set.symmetric_difference(other)`

返回新集合，分别包含任一集合中的项、共有的项、仅本集合中的项、恰在一个集合中的项。

`set.update(other)`

`set.intersection_update(other)`

`set.difference_update(other)`

`set.symmetric_difference_update(other)`

用相应的并、交、差或对称差的结果就地修改集合。

`set.copy()`

`set.clear()`

分别返回浅副本和移除所有元素。

## 文本序列类型

字符串不可变。返回字符串的方法不会修改接收者。字节串下标返回整数，字符串下标返回单字符字符串。

`str.find(sub[, start[, end]])`

`str.rfind(sub[, start[, end]])`

返回给定范围内最左或最右匹配的起始下标。找不到时返回 −1。

`str.index(sub)`

`str.rindex(sub)`

与 `find`、`rfind` 相似，找不到时引发 `ValueError`。

`str.count(sub)`

计算不重叠匹配的次数。

`str.startswith(prefix)`

`str.endswith(suffix)`

检测开头或末尾是否匹配。

`str.split([sep[, maxsplit]])`

`str.rsplit([sep[, maxsplit]])`

从左或从右开始分割，返回子串列表。省略分隔符时按连续空白分割。

`str.join(iterable)`

以接收者为分隔符拼接各字符串。出现非字符串元素时引发 `TypeError`。

`str.strip([chars])`

`str.lstrip([chars])`

`str.rstrip([chars])`

从两端、左端或右端移除属于指定字符集合的字符，默认为空白字符。

`str.replace(old, new[, count])`

将 old 的非重叠匹配替换为 new，最多替换 count 次。

`str.lower()`

`str.upper()`

分别返回小写或大写副本。

`str.isalpha()`

`str.isdigit()`

`str.isspace()`

判断字符串是否非空且所有字符分别为字母、数字或空白。

`str.islower()`

`str.isupper()`

测试有大小写的字符是否全部为小写或大写。至少要有一个此类字符。

`str.format(*args)`

将替换字段换为相应实参的表示。双写花括号产生字面花括号。

```python
fields = "  2,5,9  ".strip().split(",")
print("-".join(fields))          # 2-5-9
print("n={}".format(len(fields)))  # n=3
```

[CASIO Python](python.zh_CN.md) » 内置类型　|　[上一页](python-11-builtins.zh_CN.md)　|　[下一页](python-12-types-exceptions.zh_CN.md)
