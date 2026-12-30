# 内置类型

数值、序列、映射和集合的构造函数见[内置函数](python-11-builtins.zh_CN.md)。下文用所属类型标明实例方法。例如 `list.append(x)` 表示在列表 `a` 上调用 `a.append(x)`。除非另有说明，原地修改容器的方法返回 `None`。

| 分类 | 条目 |
| --- | --- |
| 序列类型 | [list.count](python-12-methods.zh_CN.md#api-list.count) · [tuple.count](python-12-methods.zh_CN.md#api-tuple.count) · [list.index](python-12-methods.zh_CN.md#api-list.index) · [tuple.index](python-12-methods.zh_CN.md#api-tuple.index) |
| 列表 | [append](python-12-methods.zh_CN.md#api-list.append) · [extend](python-12-methods.zh_CN.md#api-list.extend) · [insert](python-12-methods.zh_CN.md#api-list.insert) · [remove](python-12-methods.zh_CN.md#api-list.remove) · [pop](python-12-methods.zh_CN.md#api-list.pop) · [clear](python-12-methods.zh_CN.md#api-list.clear) · [copy](python-12-methods.zh_CN.md#api-list.copy) · [reverse](python-12-methods.zh_CN.md#api-list.reverse) · [sort](python-12-methods.zh_CN.md#api-list.sort) |
| 映射类型 | [get](python-12-methods.zh_CN.md#api-dict.get) · [setdefault](python-12-methods.zh_CN.md#api-dict.setdefault) · [pop](python-12-methods.zh_CN.md#api-dict.pop) · [popitem](python-12-methods.zh_CN.md#api-dict.popitem) · [keys](python-12-methods.zh_CN.md#api-dict.keys) · [values](python-12-methods.zh_CN.md#api-dict.values) · [items](python-12-methods.zh_CN.md#api-dict.items) · [fromkeys](python-12-methods.zh_CN.md#api-dict.fromkeys) · [update](python-12-methods.zh_CN.md#api-dict.update) · [copy](python-12-methods.zh_CN.md#api-dict.copy) · [clear](python-12-methods.zh_CN.md#api-dict.clear) |
| 集合类型 | [add](python-12-methods.zh_CN.md#api-set.add) · [discard](python-12-methods.zh_CN.md#api-set.discard) · [remove](python-12-methods.zh_CN.md#api-set.remove) · [pop](python-12-methods.zh_CN.md#api-set.pop) · [isdisjoint](python-12-methods.zh_CN.md#api-set.isdisjoint) · [issubset](python-12-methods.zh_CN.md#api-set.issubset) · [issuperset](python-12-methods.zh_CN.md#api-set.issuperset) · [union](python-12-methods.zh_CN.md#api-set.union) · [intersection](python-12-methods.zh_CN.md#api-set.intersection) · [difference](python-12-methods.zh_CN.md#api-set.difference) · [symmetric_difference](python-12-methods.zh_CN.md#api-set.symmetric_difference) · [update](python-12-methods.zh_CN.md#api-set.update) · [intersection_update](python-12-methods.zh_CN.md#api-set.intersection_update) · [difference_update](python-12-methods.zh_CN.md#api-set.difference_update) · [symmetric_difference_update](python-12-methods.zh_CN.md#api-set.symmetric_difference_update) · [copy](python-12-methods.zh_CN.md#api-set.copy) · [clear](python-12-methods.zh_CN.md#api-set.clear) |
| 文本序列类型 | [find](python-12-methods.zh_CN.md#api-str.find) · [rfind](python-12-methods.zh_CN.md#api-str.rfind) · [index](python-12-methods.zh_CN.md#api-str.index) · [rindex](python-12-methods.zh_CN.md#api-str.rindex) · [count](python-12-methods.zh_CN.md#api-str.count) · [startswith](python-12-methods.zh_CN.md#api-str.startswith) · [endswith](python-12-methods.zh_CN.md#api-str.endswith) · [split](python-12-methods.zh_CN.md#api-str.split) · [rsplit](python-12-methods.zh_CN.md#api-str.rsplit) · [join](python-12-methods.zh_CN.md#api-str.join) · [strip](python-12-methods.zh_CN.md#api-str.strip) · [lstrip](python-12-methods.zh_CN.md#api-str.lstrip) · [rstrip](python-12-methods.zh_CN.md#api-str.rstrip) · [replace](python-12-methods.zh_CN.md#api-str.replace) · [lower](python-12-methods.zh_CN.md#api-str.lower) · [upper](python-12-methods.zh_CN.md#api-str.upper) · [isalpha](python-12-methods.zh_CN.md#api-str.isalpha) · [isdigit](python-12-methods.zh_CN.md#api-str.isdigit) · [isspace](python-12-methods.zh_CN.md#api-str.isspace) · [islower](python-12-methods.zh_CN.md#api-str.islower) · [isupper](python-12-methods.zh_CN.md#api-str.isupper) · [format](python-12-methods.zh_CN.md#api-str.format) |
| 字节与整数 | [from_bytes](python-12-methods.zh_CN.md#api-int.from_bytes) · [to_bytes](python-12-methods.zh_CN.md#api-int.to_bytes) |
| 字节串方法 | [find](python-12-methods.zh_CN.md#api-bytes.find) · [rfind](python-12-methods.zh_CN.md#api-bytes.rfind) · [index](python-12-methods.zh_CN.md#api-bytes.index) · [rindex](python-12-methods.zh_CN.md#api-bytes.rindex) · [count](python-12-methods.zh_CN.md#api-bytes.count) · [startswith](python-12-methods.zh_CN.md#api-bytes.startswith) · [endswith](python-12-methods.zh_CN.md#api-bytes.endswith) · [split](python-12-methods.zh_CN.md#api-bytes.split) · [rsplit](python-12-methods.zh_CN.md#api-bytes.rsplit) · [join](python-12-methods.zh_CN.md#api-bytes.join) · [strip](python-12-methods.zh_CN.md#api-bytes.strip) · [lstrip](python-12-methods.zh_CN.md#api-bytes.lstrip) · [rstrip](python-12-methods.zh_CN.md#api-bytes.rstrip) · [replace](python-12-methods.zh_CN.md#api-bytes.replace) · [lower](python-12-methods.zh_CN.md#api-bytes.lower) · [upper](python-12-methods.zh_CN.md#api-bytes.upper) · [isalpha](python-12-methods.zh_CN.md#api-bytes.isalpha) · [isdigit](python-12-methods.zh_CN.md#api-bytes.isdigit) · [isspace](python-12-methods.zh_CN.md#api-bytes.isspace) · [islower](python-12-methods.zh_CN.md#api-bytes.islower) · [isupper](python-12-methods.zh_CN.md#api-bytes.isupper) · [format](python-12-methods.zh_CN.md#api-bytes.format) |
| 整数序列 range | [start](python-12-methods.zh_CN.md#api-range.start) · [stop](python-12-methods.zh_CN.md#api-range.stop) · [step](python-12-methods.zh_CN.md#api-range.step) |
| 数字类型 int、float 与 complex | [real](python-12-methods.zh_CN.md#api-complex.real) · [imag](python-12-methods.zh_CN.md#api-complex.imag) |
| 生成器迭代器 | [send](python-12-methods.zh_CN.md#api-generator.send) · [throw](python-12-methods.zh_CN.md#api-generator.throw) · [close](python-12-methods.zh_CN.md#api-generator.close) |

<a id="section-1"></a>

## 逻辑值检测

`None`、`False`、数值零以及空的标准容器为假。非空容器为真，即使所有元素本身都为假。`bool([0])` 因此为 `True`。逻辑运算的返回值见[表达式](python-05-expressions.zh_CN.md)。

真值检测针对容器本身。要检查其中的元素，使用 [all](python-11-builtins.zh_CN.md#api-all) 或 [any](python-11-builtins.zh_CN.md#api-any)。非空容器也可能没有任何真值元素。

| `s` | `bool(s)` | `all(s)` | `any(s)` |
| --- | --- | --- | --- |
| `[]` | `False` | `True` | `False` |
| `[0]` | `True` | `False` | `False` |
| `[0, 1]` | `True` | `False` | `True` |
| `[1, 2]` | `True` | `True` | `True` |

遍历映射得到的是键。若要检查是否有真值的记录，写成 `any(d.values())`。键为零时该键的真值为假，即使它对应的值非零。

`bool` 只有 `False` 和 `True` 两个值。参与整数运算时，两者分别按 0 和 1 处理。`True + True` 为 2。整数键 `1` 和布尔键 `True` 指向同一个字典条目。OS 3.50 将 `bool` 与 `int` 视作两个独立类型，`issubclass(bool, int)` 和 `isinstance(True, int)` 均为假。

<a id="section-2"></a>

## 序列类型

对列表、元组、字符串和字节串，`s[i]` 取得一项，`s[i:j]` 取得从 i 到 j 之前的子序列。切片边界会截到有效范围，单项下标越界则引发 `IndexError`。`+` 拼接同类序列，`*` 按整数次数重复。

切片操作由序列类型实现。以下各列均以长度为 4 的序列为例。

| 类型 | `s[1:3]` | `s[::-1]` | `s[::2]` |
| --- | --- | --- | --- |
| `[0, 1, 2, 3]` | `[1, 2]` | `[3, 2, 1, 0]` | `[0, 2]` |
| `"abcd"` | `"bc"` | `NotImplementedError` | `NotImplementedError` |
| `b"abcd"` | `b"bc"` | `NotImplementedError` | `NotImplementedError` |
| `(0, 1, 2, 3)` | `(1, 2)` | `NotImplementedError` | `NotImplementedError` |

列表和元组都提供 `count` 与 `index`。参与比较的每一项本身也可以是序列。比较只针对外层元素，因此 `[1, [1], 1].count(1)` 返回 2。

<a id="api-list.count"></a>

`list.count(x)`

返回列表中等于 `x` 的元素个数。重复出现的引用分别计数。`[[1], [1]].count([1])` 为 2。

这里计数的是相等的项。`[1, True, 1.0].count(1)` 为 3。若只需判断值是否出现，`1 in values` 在第一处匹配时即可结束。

<a id="api-tuple.count"></a>

`tuple.count(x)`

返回元组中等于 `x` 的元素个数。`(1, 0, 1).count(1)` 为 2。

值不存在时返回零。成员检测可以在首次匹配时结束，若无须知道次数可使用 `x in s`。

<a id="api-list.index"></a>

`list.index(x[, start[, end]])`

返回列表中第一项等于 `x` 的下标。只搜索切片 `a[start:end]` 对应的部分。结果相对于列表开头，找不到时引发 `ValueError`。

<a id="api-tuple.index"></a>

`tuple.index(x[, start[, end]])`

返回元组中第一项等于 `x` 的下标。搜索从 `start` 开始，在 `end` 之前结束。`(4, 2, 4).index(4, 1)` 为 2。将搜索范围限制到下标 1 时，两处匹配都被排除，`(4, 2, 4).index(4, 1, 2)` 引发 `ValueError`。

<a id="section-3"></a>

## 列表

修改列表时，所有指向同一列表的名称都能观察到变化。下列原地修改列表的方法中，只有 `pop` 返回元素，其余均返回 `None`。按值查找时使用相等比较。下标从 0 开始，负下标从末尾倒数。

<a id="api-list.append"></a>

`list.append(x)`

将 x 作为一项追加。

追加列表会存入对该列表的一份引用。之后仍可通过原引用修改其中的元素。循环内反复追加同一个可变的行对象会产生多个指向同一行的引用。若需保留当时的行内容，可追加 `row[:]` 这个浅副本。

<a id="api-list.extend"></a>

`list.extend(iterable)`

按迭代顺序逐项追加。

用 `(2, 3)` 扩展 `[1]` 得到 `[1, 2, 3]`。用 `"AB"` 扩展则追加两个独立字符。要把整行文本保存为一项，用 `append`。

<a id="api-list.insert"></a>

`list.insert(i, x)`

在下标 i 之前插入 x。

下标为 0 时插在开头，等于当前长度时插在末尾。对于非空列表，`-1` 表示插在原末项之前。插入位置及其后的元素依次向右移动一位。

<a id="api-list.remove"></a>

`list.remove(x)`

移除第一个等于 x 的元素。找不到时引发 `ValueError`。

若 `a = [4, 2, 4]`，则 `a.remove(4)` 后剩下 `[2, 4]`。若按位置删除，使用 `del a[i]` 或 `a.pop(i)`。从左向右遍历时删除当前位置，会使下一项左移，循环可能跳过它。

<a id="api-list.pop"></a>

`list.pop([i])`

移除并返回下标 i 的项。默认移除末项。空列表或无效下标引发 `IndexError`。

把 `append` 和 `pop()` 配合使用，可以用列表实现栈。每次移除前先检查列表是否为空。从末尾移除时，其余元素无须移动。

```python
stack = []
for value in [3, 7, 2]:
    stack.append(value)
while stack:
    print(stack.pop())  # 2, 7, 3
```

<a id="api-list.clear"></a>

`list.clear()`

移除所有元素。引用同一列表的其他名称也会看到空列表。

效果等同于 `del a[:]`。若 `b = a`，执行 `a.clear()` 后 `len(b)` 为零。执行 `a = []` 则只使 `a` 指向新列表。

<a id="api-list.copy"></a>

`list.copy()`

返回浅副本，等价于 `a[:]`。

替换副本中的某一项不影响原列表对应位置。修改两份列表共同引用的对象时，双方都能看到修改。多行列表的复制见[容器与引用](python-03-collections.zh_CN.md#section-3)。

<a id="api-list.reverse"></a>

`list.reverse()`

就地反转元素顺序，返回 `None`。

反转无须比较元素，因而也适用于含不同类型的列表。若要保留原列表，切片 `a[::-1]` 会得到倒序的浅副本。逐项从后向前访问时，使用 `range(len(a) - 1, -1, -1)` 可以省去这个副本。

<a id="api-list.sort"></a>

`list.sort(*, key=None, reverse=False)`

就地排序，返回 `None`。若要保留原列表，请使用 [sorted](python-11-builtins.zh_CN.md)。

传入 `key=abs` 可按绝对值排序，比较时使用键值，存入列表的数仍保留原符号。若输入混合了整数和文本，定义一个将所有元素映射为可比较值的键函数。只想颠倒现有顺序而无须比较时，用 `reverse()`。

```python
a = [3, 1]
a.append([2, 4])
print(a.pop())  # [2, 4]
a.extend([2, 4])
a.sort()
print(a)        # [1, 2, 3, 4]
```

比较键相同时，原来的先后次序可能改变。若同一分数下要按登记顺序排列，使用 `(score, index)` 作为比较键，详见 [sorted](python-11-builtins.zh_CN.md#api-sorted)。

<a id="section-4"></a>

## 映射类型

字典把可哈希的键映射到值。`d[k]` 在缺键时引发 `KeyError`。迭代字典得到它的键。

`d[k] = value` 会新建条目或替换等值键对应的值。只有新建条目才增加长度。若需区分键缺失和显式保存的 `None`，用 `k in d`。当存入的是零或空串时，`if d.get(k):` 也会判为假。

<a id="api-dict.get"></a>

`dict.get(key[, default])`

返回关联的值。缺键时返回 default 或 `None`，保留字典不变。

`d.get(k, 0) + 1` 可用于计数。若键存在而值恰好为 `None`，仍然返回 `None`。要区别缺少的键和存在但值为 `None` 的键，使用 `k in d`。

<a id="api-dict.setdefault"></a>

`dict.setdefault(key[, default])`

缺键时先插入默认值。返回键所关联的值。

利用返回值可以在一个表达式中按键分组。已有的键保留原列表。即使最终不用默认值，用作默认值的表达式仍会在调用前求值。

```python
groups = {}
for word in ["red", "blue", "rose"]:
    groups.setdefault(word[0], []).append(word)
print(groups["r"])  # ['red', 'rose']
```

<a id="api-dict.pop"></a>

`dict.pop(key[, default])`

移除并返回对应值。缺键且未指定默认值时引发 `KeyError`。

若键缺失且给定了默认值，直接返回它，不会在映射中增加新条目。因而在无需知道先前状态时，`d.pop(k, None)` 可以删除可选字段。

<a id="api-dict.popitem"></a>

`dict.popitem()`

移除并返回一对键和值。空字典引发 `KeyError`。

选择哪一对由实现决定。若要按指定顺序访问且保留条目，使用 `for k in sorted(d):` 并读取 `d[k]`。每次成功调用 `popitem`，字典本身都会缩短。

<a id="api-dict.keys"></a>

`dict.keys()`

返回键的视图。视图保留对原字典的引用，随后插入或删除键都会影响下一次迭代的结果。只需要依次处理键时可直接遍历字典。

键视图跟随原字典而变。要保留取得视图时的全部键，可用 `list(d)`。需要按字母顺序列出字符串键时，用 `sorted(d)`。

<a id="api-dict.values"></a>

`dict.values()`

返回值的视图。多个键可以有相同的值，这些值在迭代时会重复出现。`sum(d.values())` 累加所有条目的值。

不同键可以对应相同的值。`sum({"a": 2, "b": 2}.values())` 为 4。为每个值保留键时，改为遍历 `items()`。

<a id="api-dict.items"></a>

`dict.items()`

返回 `(key, value)` 对的视图。`for key, value in d.items():` 在每次迭代中解包一对。遍历视图时不要增删键。要在循环中删除条目，可先用 `list(d)` 保存循环开始时的键。

```python
d = {"a": 0, "b": 2}
for k in list(d):
    if d[k] == 0:
        del d[k]
print(list(d.items()))  # [('b', 2)]
```

OS 3.50 的视图不提供长度。`len(d.keys())` 引发 `TypeError`，`bool({}.keys())` 为真。检测空字典用 `if not d:`，统计条目用 `len(d)`。

<a id="api-dict.fromkeys"></a>

`dict.fromkeys(iterable[, value])`

创建以各输入项为键的新字典。各键引用相同的 value。

省略值时使用 `None`。对于 `dict.fromkeys("ab", [])`，向键 `"a"` 对应的列表追加一项后，从 `"b"` 取得的列表也会变化。若各键应有独立列表，在循环体或字典推导式中分别创建。

<a id="api-dict.update"></a>

`dict.update([other], **kwargs)`

写入其他映射或键值对序列的各项，覆盖同名键。

返回 `None`。原有键若未出现在更新数据中，其值保持不变。键值对序列可多次提供同一键，最后一个值保留在字典中。

也可按关键字更新。例如 `d.update(x=1, y=2)` 把字符串键 `"x"` 和 `"y"` 分别关联到 1 和 2。

<a id="api-dict.copy"></a>

`dict.copy()`

返回字典的浅副本。两份字典各自维护其条目，键和值仍然共享。

若 `old = {"a": [1]}` 且 `new = old.copy()`，执行 `new["a"].append(2)` 会使 `old["a"]` 变为 `[1, 2]`。给 `new["a"]` 重新赋一个列表才会使这个键在两份映射中指向不同对象。

<a id="api-dict.clear"></a>

`dict.clear()`

移除所有条目。已有视图也随之变空。

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
keys = counts.keys()
print(counts["a"])  # 2
counts.clear()
print(list(keys))   # []
```

<a id="section-5"></a>

## 集合类型

集合为每个不同的值保存一个代表，元素必须可哈希。迭代顺序不代表位置。以下示例用 `sorted` 统一输出顺序。添加、丢弃、删除、清空或更新元素的方法成功时返回 `None`。

<a id="api-set.add"></a>

`set.add(x)`

把 `x` 加入集合。若有相等的元素，集合的长度不变。不可哈希的元素引发 `TypeError`。

<a id="api-set.discard"></a>

`set.discard(x)`

若存在 `x` 则将其移除。连续两次丢弃同一个值，第二次操作不改变集合。

适合撤销可重复发出的标记。例如，`pending.discard(name)` 执行两次后仍满足 `name not in pending`。如果缺少标记本身就是错误，使用 `remove`。

<a id="api-set.remove"></a>

`set.remove(x)`

移除 `x`。若集合中没有 `x`，引发 `KeyError`。例如从待处理集合移除刚处理完的编号时，此异常能发现编号重复。

<a id="api-set.pop"></a>

`set.pop()`

移除并返回任一元素。空集合引发 `KeyError`。

集合没有首项或末项的概念。若须优先取最小值，先求 `x = min(s)`，再执行 `s.remove(x)`，这要求元素之间能够比较大小。

<a id="api-set.isdisjoint"></a>

`set.isdisjoint(other)`

两者没有公共元素时返回 `True`。空集与任一集合都不相交，包括它自身。

<a id="api-set.issubset"></a>

`set.issubset(other)`

若集合的每一项都出现在 `other` 中，返回 `True`。对集合操作数，相应运算符是 `<=`，真子集测试用 `<`。

`{1, 2}.issubset([2, 2, 1])` 为真。成员出现的次数无关紧要。空集是包括自身在内的任一集合的子集。

<a id="api-set.issuperset"></a>

`set.issuperset(other)`

若 `other` 的每一项都在集合中，返回 `True`。集合是自身的超集。集合间的 `>` 要求左侧还含有右侧没有的项。

<a id="api-set.union"></a>

`set.union(other)`

返回并集，包含至少在一方出现的元素。方法接受一个可迭代对象，因此 `{1}.union([2, 2])` 得到 `{1, 2}`。中缀并集运算符要求两边都是集合。

<a id="api-set.intersection"></a>

`set.intersection(other)`

返回交集，只含双方共有的元素。`a.intersection(b)` 接受一个可迭代对象。若 `b` 是集合，也可写成 `a & b`。

<a id="api-set.difference"></a>

`set.difference(*others)`

返回差集，包含当前集合中没有出现在其余任何输入中的元素。`{1, 2, 3}.difference([1], [3])` 的结果是 `{2}`。

<a id="api-set.symmetric_difference"></a>

`set.symmetric_difference(other)`

返回对称差集，只保留恰在一方出现的元素。若 `b` 为集合，`a.symmetric_difference(b)` 等价于 `a ^ b`。

以下示例对同一对集合分别求并集、交集、差集和对称差集。

```python
a = {1, 2, 3}
b = {2, 4}
print(sorted(a.union(b)))                 # [1, 2, 3, 4]
print(sorted(a.intersection(b)))          # [2]
print(sorted(a.difference(b)))            # [1, 3]
print(sorted(a.symmetric_difference(b)))  # [1, 3, 4]
```

交换两个集合会改变普通差集的结果。此处 `b.difference(a)` 只含 4。对称差集保留恰好属于一个集合的元素，与操作数顺序无关。

<a id="api-set.update"></a>

`set.update(*others)`

将各输入中的元素加入本集合。可传多个可迭代对象。`a.update([1], [2])` 与依次调用 `a.add(1)`、`a.add(2)` 的效果相同。

<a id="api-set.intersection_update"></a>

`set.intersection_update(other)`

只保留也出现在 `other` 中的项。此方法接收一个可迭代对象。对三个集合取交集可依次调用两次。

<a id="api-set.difference_update"></a>

`set.difference_update(*others)`

从本集合中删去在任一输入中出现的元素。可传多个可迭代对象。输入中重复的值只会使集合中的相应项删去一次。

<a id="api-set.symmetric_difference_update"></a>

`set.symmetric_difference_update(other)`

用对称差集替换当前内容。`a` 和 `b` 为集合时，调用一次 `a.symmetric_difference_update(b)` 会反转 `b` 中每一项在 `a` 中的成员资格。

用相应的并、交、差或对称差的结果就地修改集合。

指向同一集合的名称能观察到更新。先执行 `b = a`，再执行 `a.intersection_update(allowed)`，则 `b` 指向的也是缩小后的集合。要保留原集合，可写 `a = a.intersection(allowed)`。

<a id="api-set.copy"></a>

`set.copy()`

返回集合的浅副本。添加和移除元素只改变各自的集合。

<a id="api-set.clear"></a>

`set.clear()`

移除所有元素。`s.clear()` 之后 `len(s)` 为 0，`s` 仍是同一个集合。

<a id="section-6"></a>

## 文本序列类型

字符串不可变。返回字符串的方法不会修改接收者。字节串下标返回整数，字符串下标返回单字符字符串。

<a id="api-str.find"></a>

`str.find(sub[, start[, end]])`

返回 `sub` 在指定区间内最左一次匹配的起始下标。区间边界按切片规则处理。找不到时返回 −1。如果只需判断是否包含子串，使用 `sub in s`。

<a id="api-str.rfind"></a>

`str.rfind(sub[, start[, end]])`

返回给定范围内最左或最右匹配的起始下标。找不到时返回 −1。

可选边界指定搜索区域。返回的下标仍从原字符串的开头计算。判断是否找到时与 `-1` 比较或检查 `>= 0`。直接做真值检测会把有效下标零判为假，把失败值 −1 判为真。

```python
name = "run.3.py"
print(name.find("."), name.rfind("."))  # 3 5
print(name.find(".", 4))                # 5
print(name.find("x"))                   # -1
```

<a id="api-str.index"></a>

`str.index(sub[, start[, end]])`

返回最左一次匹配的起始下标。找不到时引发 `ValueError`。在要求每一行都含有分隔符的文本中，`line.index("=")` 可同时检查分隔符并给出位置。

<a id="api-str.rindex"></a>

`str.rindex(sub[, start[, end]])`

返回最右一次匹配的起始下标。与 `rfind` 不同，找不到时引发 `ValueError`。`"a.b.py".rindex(".")` 为 3。

<a id="api-str.count"></a>

`str.count(sub[, start[, end]])`

计算不重叠匹配的次数。

`"aaaa".count("aa")` 为 2。找到一处后从最后一个匹配字符之后继续。边界参数可以限制统计区间。例如 `"ababa".count("a", 1, 4)` 为 1。

<a id="api-str.startswith"></a>

`str.startswith(prefix[, start])`

检测从 `start` 开始的文本是否以 `prefix` 开头。省略 `start` 时从下标 0 开始。`prefix` 必须是字符串。本机不接受前缀元组，可用 `any(s.startswith(p) for p in prefixes)` 测试多个前缀。

<a id="api-str.endswith"></a>

`str.endswith(suffix)`

字符串以 `suffix` 结尾时返回 `True`。匹配区分大小写。对 ASCII 文件后缀，`name.lower().endswith(".py")` 可同时接受大写字母。

OS 3.50 上 `"abc".endswith("c", 1)` 引发 `NotImplementedError`。给 `startswith` 或 `endswith` 同时传入起止边界会引发 `TypeError`。对限定区间的检测可以先切片，例如 `"run.py"[1:3].endswith("n")` 为真。

<a id="api-str.split"></a>

`str.split([sep[, maxsplit]])`

从左向右分割字符串，返回子串列表。省略 `sep` 或指定 `None` 时，连续的空白算作一个分隔符，忽略首尾空白。空字符串或全空白字符串在这种情况下得到空列表。

指定非空分隔符时，`"".split(",")` 为 `[""]`。`"a,b,c".split(",", 1)` 只在第一个逗号处分割，得到 `["a", "b,c"]`。

<a id="api-str.rsplit"></a>

`str.rsplit([sep[, maxsplit]])`

从左或从右开始分割，返回子串列表。省略分隔符时按连续空白分割。

显式分隔符会保留相邻分隔符之间以及首尾的空字段。分隔符为空串时引发 `ValueError`。非负的分割次数上限限制切分点个数，结果最多有 `maxsplit + 1` 项。从右边开始切分时，各字段在结果中仍按原序排列。

```python
print(" a  b ".split())          # ['a', 'b']
print("a,,b,".split(","))        # ['a', '', 'b', '']
print("a.b.py".rsplit(".", 1))   # ['a.b', 'py']
```

按空白分割且不限次数时可直接用 `rsplit()`。在 OS 3.50 上，`rsplit(None, 1)` 引发 `NotImplementedError`。需要限制从右边开始的分割次数时，请显式给出分隔符。

<a id="api-str.join"></a>

`str.join(iterable)`

以接收者为分隔符拼接各字符串。出现非字符串元素时引发 `TypeError`。

输入为空时得到空串。输入只有一个字符串时不插入分隔符。若输入是数值，先逐项转换。例如 `",".join(str(x) for x in [2, 3])` 得到 `"2,3"`。

<a id="api-str.strip"></a>

`str.strip([chars])`

从两端移除指定集合中的字符。省略参数时移除空白。只含待移除字符时返回空串。例如 `"000".strip("0")` 为 `""`。

`"ab12ba".strip("ab")` 为 `"12"`。只要端点字符是 `a` 或 `b` 就会继续去除。要去掉恰好一个已知前缀，先用 `startswith` 确定前缀存在，再取 `s[len(prefix):]`。

<a id="api-str.lstrip"></a>

`str.lstrip([chars])`

从左端移除指定集合中的字符。遇到第一个不属于该集合的字符即停止。`"  x  ".lstrip()` 保留末尾两个空格。

<a id="api-str.rstrip"></a>

`str.rstrip([chars])`

从两端、左端或右端移除属于指定字符集合的字符，默认为空白字符。

参数列出可反复移除的字符，移除顺序不限。例如 `"abba2ba".strip("ab")` 剩下 `"2"`。若只要移除一次完整的后缀，用 `endswith` 检测，再按其确切长度切片。

<a id="api-str.replace"></a>

`str.replace(old, new[, count])`

将 old 的非重叠匹配替换为 new，最多替换 count 次。

替换从左向右进行。第三个实参为 1 时只替换首次出现的位置。新字符串为空串时相当于删除匹配内容。本次操作不会再次检查刚插入的文本。

若查找的字符串为空，匹配位置在首字符之前、相邻字符之间和末字符之后。`"abc".replace("", ".")` 得到 `".a.b.c."`。

<a id="api-str.lower"></a>

`str.lower()`

返回将大写 ASCII 字母改为小写的字符串。`"A1.PY".lower()` 为 `"a1.py"`。

<a id="api-str.upper"></a>

`str.upper()`

返回将小写 ASCII 字母改为大写的字符串。`"a-1".upper()` 为 `"A-1"`。

<a id="api-str.isalpha"></a>

`str.isalpha()`

对非空 ASCII 字符串，所有字符均为英文字母时返回 `True`。下划线不属于字母，`"a_b".isalpha()` 为假。

<a id="api-str.isdigit"></a>

`str.isdigit()`

对非空 ASCII 字符串，所有字符均在 `"0"` 至 `"9"` 之间时返回 `True`。`"003".isdigit()` 为真。

`"-3"`、`"1.0"` 和 `" 7"` 都含非数字字符。若允许空白和正负号，可直接调用 `int` 并处理 `ValueError`，使判定与实际转换采用同一套规则。

<a id="api-str.isspace"></a>

`str.isspace()`

字符串非空且每个字符都是空白时返回 `True`。空格、制表符和换行符都是空白。`" \n".isspace()` 为真，`"".isspace()` 为假。

<a id="api-str.islower"></a>

`str.islower()`

至少含一个小写字母且没有大写字母时返回 `True`。`"a2".islower()` 为真，`"2".islower()` 为假。

<a id="api-str.isupper"></a>

`str.isupper()`

至少含一个大写字母且没有小写字母时返回 `True`。`"A2".isupper()` 为真，`"Aa".isupper()` 为假。

<a id="api-str.format"></a>

`str.format(*args, **kwargs)`

返回由格式字符串和实参产生的文本。可以按位置和按关键字提供实参。字段语法、格式代码和异常见[替换字段](python-12-methods.zh_CN.md#section-8)。

将替换字段换为相应实参的表示。双写花括号产生字面花括号。

```python
fields = "  2,5,9  ".strip().split(",")
print("-".join(fields))          # 2-5-9
print("n={}".format(len(fields)))  # n=3
```

<a id="section-7"></a>

## 字节与整数

`bytes` 是不可变的字节序列。`b"AB"[0]` 得到整数 `65`，`b"AB"[:1]` 得到 `b"A"`。文本到字节的转换使用 `bytes("AB", "utf-8")`，反向转换使用 `str(b"AB", "utf-8")`。本机的 `str` 没有 `encode` 方法，`bytes` 也没有 `decode` 方法。

<a id="api-int.from_bytes"></a>

`int.from_bytes(data, byteorder)`

将字节串解释为非负整数。`"big"` 表示高位字节在前，`"little"` 表示低位字节在前。`int.from_bytes(b"AB", "big")` 的结果是 `65 * 256 + 66`，即 `16706`。

最高位不表示符号。`int.from_bytes(b"\xff", "big")` 为 255。若按八位补码解释这一个字节，可在结果大于等于 128 时减去 256。OS 3.50 不接受 `signed=True` 关键字实参。

<a id="api-int.to_bytes"></a>

`int.to_bytes(length, byteorder)`

按给定字节顺序输出 `length` 个字节。两个参数都应显式给出。写入固定宽度的字段前，检查数值是否能用相应的字节数表示。OS 3.50 在长度不足时会截去高位，例如 `(258).to_bytes(1, "big")` 得到 `b"\x02"`。

```python
n = 258
if 0 <= n < 65536:
    data = n.to_bytes(2, "big")
    print(data[0], data[1])            # 1 2
    print(int.from_bytes(data, "big")) # 258
```

负数按低位补码写出。`list((-3).to_bytes(2, "big"))` 为 `[255, 253]`。因此按无符号方式读回同一段数据得到 65533。

<a id="section-8"></a>

## 替换字段与格式说明

[字符串的 format 方法](python-12-methods.zh_CN.md#api-str.format)按从左向右的次序处理替换字段。字段外的 `{{` 和 `}}` 分别产生单个左、右花括号。

```text
field  ::= "{" [name] ["!" conversion] [":" spec] "}"
name   ::= integer | identifier
conversion ::= "s" | "r"
```

省略名称时按 0、1、2 的顺序取位置实参。显式编号可以重复使用。自动编号与显式位置编号混用会引发 `ValueError`。缺少位置实参时引发 `IndexError`，找不到命名实参时引发 `KeyError`。`!s` 先调用 `str`，`!r` 先调用 `repr`。

```python
print("{1}, {0}".format(2, 5))    # 5, 2
print("{{{0}}}={0}".format(7))   # {7}=7
print("{n!r}".format(n="x"))     # 'x'
```

本机在替换字段中查找属性和下标会引发 `NotImplementedError`。例如，改用 `"{0}".format(row[0])` 即可显示第一列的值，`"{0[0]}".format(row)` 则无法完成替换。

**格式说明**　宽度决定字段至少占多少个字符。`<` 靠左，`>` 靠右，`^` 居中。写在对齐符之前的字符用于填充。宽度不足以容纳结果时，输出仍会保留整个结果。

| 字段 | 值 | 结果 | 含义 |
| --- | --- | --- | --- |
| `{:*^6}` | `"A"` | `"**A***"` | 居中，补星号 |
| `{:05d}` | `-3` | `"-0003"` | 符号之后补零 |
| `{:+d}` | `15` | `"+15"` | 保留正号 |
| `{:#x}` | `15` | `"0xf"` | 十六进制，保留前缀 |
| `{:.2f}` | `2.5` | `"2.50"` | 小数点后两位 |
| `{:.3s}` | `"abcde"` | `"abc"` | 至多三个字符 |

整数可选用二进制 `b`、八进制 `o`、十进制 `d` 或十六进制 `x`、`X`。`c` 按字符编码输出。实数的 `f` 使用定点形式，`e` 使用科学记数法，`g` 在两者中选择，`%` 先乘 100 再附上百分号。`f` 和 `e` 的精度指定小数位数，`g` 的精度指定有效数字位数。格式化不改变数值本身。

格式说明可以从另一个实参取得宽度。下例让三行的个位对齐。最宽的编号为三位，额外的一列留给符号。

```python
for n in (7, -11, 125):
    print("[{0:>{1}}]".format(n, 4))
```

左右方括号标出字段的边界。

```text
[   7]
[ -11]
[ 125]
```

<a id="section-9"></a>

## 字节串方法

`bytes` 对象存储 0 至 255 的字节值。查找和变换方法按字节计算偏移，匹配内容使用字节串。零字节也是序列中的一项。即使切片只有一项，结果仍是字节串。使用单项下标则得到整数。

<a id="api-bytes.find"></a>

`bytes.find(sub[, start[, end]])`

返回区间中第一次匹配 `sub` 的字节偏移，找不到时返回 −1。即使查找一个字节也要用 `b"A"` 等字节串，整数参数会引发 `TypeError`。

<a id="api-bytes.rfind"></a>

`bytes.rfind(sub[, start[, end]])`

返回 `sub` 在指定区间内首次或末次出现的字节偏移。区间不含 `end`。找不到时返回 −1。例如 `b"ABAB".rfind(b"AB")` 得到 2。

<a id="api-bytes.index"></a>

`bytes.index(sub[, start[, end]])`

返回区间中第一次匹配的字节偏移。找不到时引发 `ValueError`。`b"A\x00B".index(b"\x00")` 得到 1。

<a id="api-bytes.rindex"></a>

`bytes.rindex(sub[, start[, end]])`

返回区间内最右一次匹配的字节偏移。找不到时引发 `ValueError`。

<a id="api-bytes.count"></a>

`bytes.count(sub[, start[, end]])`

统计指定区域内互不重叠的匹配次数。非空子序列不存在时返回零。例如 `b"aaa".count(b"aa")` 得到 1。

<a id="api-bytes.startswith"></a>

`bytes.startswith(prefix[, start])`

从给定的起始偏移检查前缀，省略偏移时从头开始。`b"AB".startswith(b"B", 1)` 为真。

<a id="api-bytes.endswith"></a>

`bytes.endswith(suffix)`

检测末尾是否匹配 `suffix`。`b"A\x00".endswith(b"\x00")` 为真。OS 3.50 上再传入起始偏移会引发 `NotImplementedError`。

<a id="api-bytes.split"></a>

`bytes.split([sep[, maxsplit]])`

按最左侧的分隔位置拆分成字节串列表。`b"a,b,c".split(b",", 1)` 得到 `[b"a", b"b,c"]`。省略分隔符时按 ASCII 空白分割。

<a id="api-bytes.rsplit"></a>

`bytes.rsplit([sep[, maxsplit]])`

从左边或右边开始分割，返回字节串列表。显式分隔符可包含多个字节。将分割次数限制为 1，可从记录中分离出一个字段。省略分隔符且不限分割次数时，连续空白视作一个分隔位置。

<a id="api-bytes.join"></a>

`bytes.join(iterable)`

将接收者放在相邻字段之间，拼接得到一个字节串。若输入是一组整数，用 `bytes(values)` 构造字节串。

分隔字节串可以为空。`b"".join([b"A", b"\x00", b"B"])` 生成三个字节，其中间一项为零。直接传入整数列表构造字节串时，用 `bytes([65, 0, 66])`。

<a id="api-bytes.strip"></a>

`bytes.strip([chars])`

移除两端属于 `chars` 的字节。省略参数时移除 ASCII 空白，零字节保留。

`b"\x00A\x00".strip(b"\x00")` 返回 `b"A"`。数据记录若以零填满固定宽度，而开头的零有意义，使用 `rstrip` 只从末尾去除填充。

<a id="api-bytes.lstrip"></a>

`bytes.lstrip([chars])`

只移除开头匹配的字节。`b"\x00A\x00".lstrip(b"\x00")` 留下 `b"A\x00"`。

<a id="api-bytes.rstrip"></a>

`bytes.rstrip([chars])`

分别移除两端、左端或右端的匹配字节。默认移除 ASCII 空白。`b"AB\x00\x00".rstrip(b"\x00")` 去掉尾部填充，留下 `b"AB"`。

<a id="api-bytes.replace"></a>

`bytes.replace(old, new[, count])`

自左向右将 `old` 换成 `new`，达到给定的次数上限后停止。返回的字节串与原串长度可以不同。

```python
record = b"ID=AB\x00\x00"
key, data = record.split(b"=", 1)
clean = data.rstrip(b"\x00")
print(key, len(data), len(clean))  # b'ID' 4 2
print(b":".join([key, clean]))     # b'ID:AB'
```

<a id="api-bytes.lower"></a>

`bytes.lower()`

返回将 ASCII 大写字母变为小写的字节串。`b"A1".lower()` 得到 `b"a1"`。

<a id="api-bytes.upper"></a>

`bytes.upper()`

返回将 ASCII 小写字母变为大写的字节串。其他字节的值不变。

<a id="api-bytes.isalpha"></a>

`bytes.isalpha()`

每个字节都是 ASCII 字母且序列非空时返回 `True`。`b"A1".isalpha()` 为假。

<a id="api-bytes.isdigit"></a>

`bytes.isdigit()`

每个字节都是 ASCII 数字且序列非空时返回 `True`。`b"0".isdigit()` 为真，`b"\x00".isdigit()` 为假。

<a id="api-bytes.isspace"></a>

`bytes.isspace()`

字节串非空且每个字节都是 ASCII 空白时返回 `True`。零字节不属于空白。

<a id="api-bytes.islower"></a>

`bytes.islower()`

至少含一个小写 ASCII 字母且没有大写字母时返回 `True`。`b"r2".islower()` 为真。

<a id="api-bytes.isupper"></a>

`bytes.isupper()`

至少含一个大写 ASCII 字母且没有小写字母时返回 `True`。`b"A2".isupper()` 为真。

<a id="api-bytes.format"></a>

`bytes.format(*args, **kwargs)`

计算器上的字节串也提供替换字段。在 OS 3.50 上，`b"a{}".format(7)` 返回文本字符串 `"a7"`。若要构造包含格式化数值的二进制记录，先格式化文本，再用 `bytes(text, "utf-8")` 显式转换结果。

<a id="section-10"></a>

## 整数序列 range

[range](python-11-builtins.zh_CN.md#api-range) 表示等差整数序列。对非负下标 `i`，第 `i` 项的值为 `start + i * step`。步长为正时，序列在首个大于或等于 `stop` 的值之前结束。步长为负时，在首个小于或等于 `stop` 的值之前结束。序列可以为空。

<a id="api-range.start"></a>

`range.start`

第一个候选值，默认为 0。空序列有起点，但不存在下标 0。

<a id="api-range.stop"></a>

`range.stop`

不包含在序列中的界限。`range(2, 10, 3)` 的上界为 10，最后一项为 8。

<a id="api-range.step"></a>

`range.step`

相邻两项的差，默认为 1。构造时传入零引发 `ValueError`。对子序列再取步长为 `k` 的切片，相应步长乘以 `k`。

```python
r = range(2, 10, 3)
print(r.start, r.stop, r.step)  # 2 10 3
print(len(r), r[-1])            # 3 8
print(list(r[::-1]))            # [8, 5, 2]
print(list(r[::2]))             # [2, 8]
```

若只访问其中一项，直接使用下标即可。`r.count(x)` 在 OS 3.50 上引发 `AttributeError`。由于非零步长保证每个整数至多出现一次，`int(x in r)` 可用来统计次数。

切片也可产生另一个 `range`。例如 `list(range(1, 5, 2)[::-1])` 为 `[3, 1]`，负步长反转访问的方向。在 fx-9860GIII OS 3.50 上，两个分别构造的 `range(4)` 用 `==` 比较为假。若要比较它们所代表的有限短序列，可先各自转换为列表。

<a id="section-11"></a>

## 数字类型 int、float 与 complex

同为整数的操作数相加、相减、相乘或整除得到整数。`2 ** 80` 仍能精确表示。用 `/` 相除会转为浮点运算，即使能整除，`6 / 2` 的结果也是 `3.0`。需要整数下标时用整除或 [int](python-11-builtins.zh_CN.md#api-int) 转换，注意二者对负值的方向不同。

| 表达式 | 结果 | 规则 |
| --- | --- | --- |
| `-7 // 3` | `-3` | 向下取整 |
| `int(-7 / 3)` | `-2` | 向零截断 |
| `-7 % 3` | `2` | 非零余数与除数同号 |
| `round(12.5)` | `12` | 恰在中点时取偶数 |

混合实数和复数的算术运算将实数视为虚部为零的复数。复数支持相等比较，不能用顺序比较、整除或取模。对复数取绝对值得到模。

<a id="api-complex.real"></a>

`complex.real`

以浮点数表示的实部。`(3+4j).real` 为 `3.0`。

<a id="api-complex.imag"></a>

`complex.imag`

以浮点数表示的虚部。`(3+4j).imag` 为 `4.0`。OS 3.50 的复数没有 `conjugate` 方法。可以用两个分量直接构造共轭复数。

```python
z = 3 + 4j
w = complex(z.real, -z.imag)
print(abs(z))        # 5.0
print(z*w == 25)     # True
```

<a id="section-12"></a>

## 生成器迭代器

含 `yield` 的函数在调用时返回生成器。每次执行到 `yield`，解释器保存局部绑定、当前执行的位置以及尚未退出的异常处理器。`next(g)` 或下列方法可恢复执行。

<a id="api-generator.send"></a>

`generator.send(value)`

让当前暂停的 `yield` 表达式求得 `value`。继续执行到下一次 `yield`，返回它产出的值。若生成器结束则引发 `StopIteration`。首次启动只能使用 `next(g)` 或 `g.send(None)`，提前传入其他值会引发 `TypeError`。

<a id="api-generator.throw"></a>

`generator.throw(exception)`

在暂停处引发指定异常。生成器捕获后若继续产出值，方法返回这个值。未处理的异常传播到调用者。

若处理异常之后执行 `return`，调用者得到 `StopIteration`。生成器通过 `return value` 指定的结束值可从异常的 `args` 读取。`for` 循环把正常耗尽当成迭代结束，结束值不作为循环中的最后一项。

```python
def series():
    try:
        yield 1
    except ValueError:
        yield 2
    return 7

g = series()
print(next(g))                  # 1
print(g.throw(ValueError()))    # 2
try:
    next(g)
except StopIteration as end:
    print(end.args)             # (7,)
```

<a id="api-generator.close"></a>

`generator.close()`

要求生成器结束。暂停处收到 `GeneratorExit`，执行相应的 `finally` 子句。正常关闭时返回 `None`。关闭后调用 `next` 引发 `StopIteration`。

```python
def total():
    value = 0
    while True:
        try:
            delta = yield value
        except ValueError:
            value = 0
        else:
            value += delta

g = total()
print(next(g))              # 0
print(g.send(7))            # 7
print(g.send(-2))           # 5
print(g.throw(ValueError))  # 0
g.close()
```

第一次暂停时尚未给 `delta` 赋值。`send(7)` 让赋值完成，然后在下次暂停时取得更新后的和。`throw` 在赋值之前转入异常处理器，故这次不会再加上先前的增量。
