# 内置类型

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

以下两项操作的 `s` 代表列表或元组。参与比较的每一项本身也可以是序列。比较只针对外层元素，因此 `[1, [1], 1].count(1)` 返回 2。

<a id="api-s.count"></a>

`s.count(x)`

返回列表或元组中等于 x 的项数。

<a id="api-list.count"></a>

`list.count(x)`

<a id="api-tuple.count"></a>

`tuple.count(x)`

值不存在时返回零。成员检测可以在首次匹配时结束，若无须知道次数可使用 `x in s`。

<a id="api-s.index"></a>

`s.index(x)`

返回第一项等于 x 的下标。找不到时引发 `ValueError`。

<a id="api-list.index"></a>

`list.index(x[, start[, end]])`

<a id="api-tuple.index"></a>

`tuple.index(x[, start[, end]])`

从 `start` 开始搜索，到 `end` 之前结束。返回值仍是原序列中的位置。例如 `[4, 2, 4].index(4, 1)` 返回 2。若把搜索范围缩到只含第 1 号位置，两项匹配都会被排除，引发 `ValueError`。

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

<a id="api-list.copy"></a>

`list.copy()`

返回浅副本，等价于 `a[:]`。

替换副本中的某一项不影响原列表对应位置。修改两份列表共同引用的对象时，双方都能看到修改。多行列表的复制见[容器与引用](python-03-collections.zh_CN.md#section-3)。

<a id="api-list.reverse"></a>

`list.reverse()`

就地反转元素顺序，返回 `None`。

<a id="api-list.sort"></a>

`list.sort(key=None, reverse=False)`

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

<a id="section-4"></a>

## 映射类型

字典把可哈希的键映射到值。`d[k]` 在缺键时引发 `KeyError`。迭代字典得到它的键。

`d[k] = value` 会新建条目或替换等值键对应的值。只有新建条目才增加长度。若需区分键缺失和显式保存的 `None`，用 `k in d`。当存入的是零或空串时，`if d.get(k):` 也会判为假。

<a id="api-dict.get"></a>

`dict.get(key[, default])`

返回关联的值。缺键时返回 default 或 `None`，保留字典不变。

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

<a id="api-dict.popitem"></a>

`dict.popitem()`

移除并返回一对键和值。空字典引发 `KeyError`。

选择哪一对由实现决定。若要按指定顺序访问且保留条目，使用 `for k in sorted(d):` 并读取 `d[k]`。每次成功调用 `popitem`，字典本身都会缩短。

<a id="api-dict.keys"></a>

`dict.keys()`

<a id="api-dict.values"></a>

`dict.values()`

<a id="api-dict.items"></a>

`dict.items()`

分别返回键、值和键值对的视图。遍历期间不要增删键。

用 `for key, value in d.items():` 可同时解包键和值。需要按值删除条目时，遍历 `list(d)` 可以独立保留起始时的键列表。

```python
d = {"a": 0, "b": 2}
for k in list(d):
    if d[k] == 0:
        del d[k]
print(list(d.items()))  # [('b', 2)]
```

<a id="api-dict.fromkeys"></a>

`dict.fromkeys(iterable[, value])`

创建以各输入项为键的新字典。各键引用相同的 value。

省略值时使用 `None`。对于 `dict.fromkeys("ab", [])`，向键 `"a"` 对应的列表追加一项后，从 `"b"` 取得的列表也会变化。若各键应有独立列表，在循环体或字典推导式中分别创建。

<a id="api-dict.update"></a>

`dict.update(other)`

写入其他映射或键值对序列的各项，覆盖同名键。

返回 `None`。原有键若未出现在更新数据中，其值保持不变。键值对序列可多次提供同一键，最后一个值保留在字典中。

<a id="api-dict.copy"></a>

`dict.copy()`

<a id="api-dict.clear"></a>

`dict.clear()`

分别返回浅副本和移除所有项。

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
print(counts["a"])  # 2
```

<a id="section-5"></a>

## 集合类型

集合为每个不同的值保存一个代表，元素必须可哈希。迭代顺序不代表位置。以下示例用 `sorted` 统一输出顺序。添加、丢弃、删除、清空或更新元素的方法成功时返回 `None`。

<a id="api-set.add"></a>

`set.add(x)`

<a id="api-set.discard"></a>

`set.discard(x)`

<a id="api-set.remove"></a>

`set.remove(x)`

`add` 插入元素。`discard` 和 `remove` 删除元素，只有后者在缺少 x 时引发 `KeyError`。

添加已有的值不会改变长度。排除名单中有些值原本就不在集合内时，可逐项调用 `discard`。如果缺少待删除元素意味着程序前提不成立，使用 `remove` 可以发现这种情况。

<a id="api-set.pop"></a>

`set.pop()`

移除并返回任一元素。空集合引发 `KeyError`。

<a id="api-set.isdisjoint"></a>

`set.isdisjoint(other)`

<a id="api-set.issubset"></a>

`set.issubset(other)`

<a id="api-set.issuperset"></a>

`set.issuperset(other)`

分别检测交集是否为空、本集合是否为子集、是否为超集。

集合既是自身的子集又是自身的超集。空集是任何集合的子集，与任何集合的交集都为空。若需判断真子集，同时检查包含关系和元素数严格较少。

<a id="api-set.union"></a>

`set.union(other)`

<a id="api-set.intersection"></a>

`set.intersection(other)`

<a id="api-set.difference"></a>

`set.difference(other)`

<a id="api-set.symmetric_difference"></a>

`set.symmetric_difference(other)`

返回新集合，分别包含任一集合中的项、共有的项、仅本集合中的项、恰在一个集合中的项。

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

`set.update(other)`

<a id="api-set.intersection_update"></a>

`set.intersection_update(other)`

<a id="api-set.difference_update"></a>

`set.difference_update(other)`

<a id="api-set.symmetric_difference_update"></a>

`set.symmetric_difference_update(other)`

用相应的并、交、差或对称差的结果就地修改集合。

指向同一集合的名称能观察到更新。先执行 `b = a`，再执行 `a.intersection_update(allowed)`，则 `b` 指向的也是缩小后的集合。要保留原集合，可写 `a = a.intersection(allowed)`。

<a id="api-set.copy"></a>

`set.copy()`

<a id="api-set.clear"></a>

`set.clear()`

分别返回浅副本和移除所有元素。

<a id="section-6"></a>

## 文本序列类型

字符串不可变。返回字符串的方法不会修改接收者。字节串下标返回整数，字符串下标返回单字符字符串。

<a id="api-str.find"></a>

`str.find(sub[, start[, end]])`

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

<a id="api-str.rindex"></a>

`str.rindex(sub[, start[, end]])`

与 `find`、`rfind` 相似，找不到时引发 `ValueError`。

<a id="api-str.count"></a>

`str.count(sub[, start[, end]])`

计算不重叠匹配的次数。

`"aaaa".count("aa")` 为 2。找到一处后从最后一个匹配字符之后继续。边界参数可以限制统计区间。例如 `"ababa".count("a", 1, 4)` 为 1。

<a id="api-str.startswith"></a>

`str.startswith(prefix[, start])`

<a id="api-str.endswith"></a>

`str.endswith(suffix)`

检测开头或末尾是否匹配。

OS 3.50 上，`"abc".startswith("b", 1)` 返回 `True`，`"abc".endswith("c", 1)` 则引发 `NotImplementedError`。给这两个方法同时传入起止边界会引发 `TypeError`。先取切片的写法对两种判断均适用。

若要在选定的子串上执行这两种判断，可先取切片。例如 `"run.py"[1:].startswith("un")` 为真。匹配区分大小写。对 ASCII 文件后缀，写成 `name.lower().endswith(".py")` 即可同时接受大写字母。

<a id="api-str.split"></a>

`str.split([sep[, maxsplit]])`

<a id="api-str.rsplit"></a>

`str.rsplit([sep[, maxsplit]])`

从左或从右开始分割，返回子串列表。省略分隔符时按连续空白分割。

显式分隔符会保留相邻分隔符之间以及首尾的空字段。分隔符为空串时引发 `ValueError`。非负的分割次数上限限制切分点个数，结果最多有 `maxsplit + 1` 项。从右边开始切分时，各字段在结果中仍按原序排列。

```python
print(" a  b ".split())          # ['a', 'b']
print("a,,b,".split(","))        # ['a', '', 'b', '']
print("a.b.py".rsplit(".", 1))   # ['a.b', 'py']
```

<a id="api-str.join"></a>

`str.join(iterable)`

以接收者为分隔符拼接各字符串。出现非字符串元素时引发 `TypeError`。

输入为空时得到空串。输入只有一个字符串时不插入分隔符。若输入是数值，先逐项转换。例如 `",".join(str(x) for x in [2, 3])` 得到 `"2,3"`。

<a id="api-str.strip"></a>

`str.strip([chars])`

<a id="api-str.lstrip"></a>

`str.lstrip([chars])`

<a id="api-str.rstrip"></a>

`str.rstrip([chars])`

从两端、左端或右端移除属于指定字符集合的字符，默认为空白字符。

参数列出可反复移除的字符，移除顺序不限。例如 `"abba2ba".strip("ab")` 剩下 `"2"`。若只要移除一次完整的后缀，用 `endswith` 检测，再按其确切长度切片。

<a id="api-str.replace"></a>

`str.replace(old, new[, count])`

将 old 的非重叠匹配替换为 new，最多替换 count 次。

替换从左向右进行。第三个实参为 1 时只替换首次出现的位置。新字符串为空串时相当于删除匹配内容。本次操作不会再次检查刚插入的文本。

<a id="api-str.lower"></a>

`str.lower()`

<a id="api-str.upper"></a>

`str.upper()`

分别返回小写或大写副本。

<a id="api-str.isalpha"></a>

`str.isalpha()`

<a id="api-str.isdigit"></a>

`str.isdigit()`

<a id="api-str.isspace"></a>

`str.isspace()`

判断字符串是否非空且所有字符分别为字母、数字或空白。

对于 ASCII 文本，符号或小数点都会使纯数字判断失败，即使 `"-12"` 和 `"1.5"` 都是有效的数值写法。若允许整数带符号，直接做转换并处理 `ValueError`。

<a id="api-str.islower"></a>

`str.islower()`

<a id="api-str.isupper"></a>

`str.isupper()`

测试有大小写的字符是否全部为小写或大写。至少要有一个此类字符。

<a id="api-str.format"></a>

`str.format(*args)`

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

<a id="section-8"></a>

## 格式字段与分隔符

`str.format` 中的 `{}` 按顺序取参数。数字指定位置，从 `0` 起计。冒号后的格式说明控制显示宽度和精度。`"{:03d}".format(7)` 用前导零填充到三位。`"{:.2f}".format(1.234)` 保留两位小数。

```python
print("{1}, {0}".format(2, 5))    # 5, 2
print("x={:03d}".format(7))       # x=007
print("a b c".rsplit(" ", 1))     # ['a b', 'c']
```

按空白从右拆分时，`rsplit()` 可省略分隔符。OS 3.50 对 `rsplit(None, 1)` 引发 `NotImplementedError`。需要限制拆分次数时，给出明确的分隔符。

若要在替换字段外显示一对花括号，将外层花括号双写。显式位置可以多次使用。字段宽度为短值补齐空位，较长的结果仍会完整输出。精度限制显示的小数位数，不会修改传入 `format` 的值。

```python
print("{{{0}}}={0}".format(7))   # {7}=7
print("{:03d}".format(1234))     # 1234
print("{:.2f}".format(1.237))    # 1.24
```

<a id="section-9"></a>

## 字节串方法

`bytes` 对象存储 0 至 255 的字节值。查找和变换方法按字节计算偏移，匹配内容使用字节串。零字节也是序列中的一项。即使切片只有一项，结果仍是字节串。使用单项下标则得到整数。

<a id="api-bytes.find"></a>

`bytes.find(sub[, start[, end]])`

<a id="api-bytes.rfind"></a>

`bytes.rfind(sub[, start[, end]])`

返回 `sub` 在指定区间内首次或末次出现的字节偏移。区间不含 `end`。找不到时返回 −1。例如 `b"ABAB".rfind(b"AB")` 得到 2。

<a id="api-bytes.index"></a>

`bytes.index(sub[, start[, end]])`

<a id="api-bytes.rindex"></a>

`bytes.rindex(sub[, start[, end]])`

偏移量的含义与 `find` 和 `rfind` 相同。找不到子序列时引发 `ValueError`。记录中必须存在分隔符时，可用这两个方法。

<a id="api-bytes.count"></a>

`bytes.count(sub[, start[, end]])`

统计指定区域内互不重叠的匹配次数。非空子序列不存在时返回零。例如 `b"aaa".count(b"aa")` 得到 1。

<a id="api-bytes.startswith"></a>

`bytes.startswith(prefix)`

<a id="api-bytes.endswith"></a>

`bytes.endswith(suffix)`

返回布尔值，表示前缀或后缀是否匹配。参数使用 `b"ID="` 这样的字节串。整个记录无须转换为文本。

<a id="api-bytes.split"></a>

`bytes.split([sep[, maxsplit]])`

<a id="api-bytes.rsplit"></a>

`bytes.rsplit([sep[, maxsplit]])`

从左边或右边开始分割，返回字节串列表。显式分隔符可包含多个字节。将分割次数限制为 1，可从记录中分离出一个字段。省略分隔符且不限分割次数时，连续空白视作一个分隔位置。

<a id="api-bytes.join"></a>

`bytes.join(iterable)`

将接收者放在相邻字段之间，拼接得到一个字节串。若输入是一组整数，用 `bytes(values)` 构造字节串。

<a id="api-bytes.strip"></a>

`bytes.strip([chars])`

<a id="api-bytes.lstrip"></a>

`bytes.lstrip([chars])`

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

<a id="api-bytes.upper"></a>

`bytes.upper()`

分别将 ASCII 字母转换为小写或大写，返回字节串。非字母字节保持原值。例如 `b"A1".lower()` 得到 `b"a1"`。

<a id="api-bytes.isalpha"></a>

`bytes.isalpha()`

<a id="api-bytes.isdigit"></a>

`bytes.isdigit()`

<a id="api-bytes.isspace"></a>

`bytes.isspace()`

输入非空且每个字节都是 ASCII 字母、数字或空白字符时，相应方法返回 `True`。零字节不属于这三类中的任何一类。

<a id="api-bytes.islower"></a>

`bytes.islower()`

<a id="api-bytes.isupper"></a>

`bytes.isupper()`

检查字母的大小写，至少要有一个字母。因此 `b"r2".islower()` 为真，`b"2".islower()` 为假。

<a id="api-bytes.format"></a>

`bytes.format(*args)`

计算器上的字节串也提供替换字段。在 OS 3.50 上，`b"a{}".format(7)` 返回文本字符串 `"a7"`。若要构造包含格式化数值的二进制记录，先格式化文本，再用 `bytes(text, "utf-8")` 显式转换结果。
