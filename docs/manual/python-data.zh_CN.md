# 6. 数据结构

列表、元组和字符串都属于序列，支持按位置索引和切片。字典通过键提取值。集合保存互不重复的元素，适用于成员检测和集合运算。选择数据结构时，通常要考虑哪些操作最频繁，以及对象的内容是否需要修改。

<a id="section-1"></a>

## 6.1. 列表方法和栈

用列表实现栈时，最后添加的元素最先取出，称为“后进先出”。用 `append` 把一项添加到栈顶，用不带索引的 `pop` 取出并返回栈顶的元素。

```pycon
>>> stack = [3, 4, 5]
>>> stack.append(6)
>>> stack.append(7)
>>> stack
[3, 4, 5, 6, 7]
>>> stack.pop()
7
>>> stack
[3, 4, 5, 6]
>>> stack.pop()
6
>>> stack.pop()
5
>>> stack
[3, 4]
```

`pop(i)` 删除并返回索引为 `i` 的元素。`remove(x)` 删除第一个等于 `x` 的元素。`del` 语句也可以按索引删除元素。`insert`、`remove` 和 `sort` 这类仅修改列表的方法返回 `None`。

```pycon
>>> a = [3, 1, 2, 1]
>>> a.remove(1)
>>> a
[3, 2, 1]
>>> a.sort()
>>> a
[1, 2, 3]
>>> del a[0]
>>> a
[2, 3]
```

列表也可以用作先进先出的队列。不过，在列表末尾添加和删除元素很快，在开头插入或删除元素却需要移动后面的所有元素。对于较长的队列，可用索引标记队首，积累一段已处理的数据后再一次性截去。

<a id="section-2"></a>

## 6.2. 元组、序列解包和列表推导式

元组由逗号分隔的值组成。语句 `t = 12345, 54321, "hello!"` 将三个值打包为一个元组。反向操作称为序列解包，适用于多种可迭代对象。在未使用星号目标时，左边的变量数必须与右边的元素数相同。

```pycon
>>> t = 12345, 54321, "hello!"
>>> t[0]
12345
>>> x, y, z = t
>>> z
'hello!'
```

空元组写作 `()`。单元素元组需要在元素后面加逗号。元组的元素不能重新赋值，但它可以包含列表等可变对象。

```pycon
>>> empty = ()
>>> singleton = 'hello',
>>> len(empty)
0
>>> len(singleton)
1
>>> singleton
('hello',)
```

列表推导式常用于对序列中的每个元素执行某项操作，或选取满足条件的元素。方括号内是一个表达式，后面跟一个 `for` 子句以及零个或多个 `for` 或 `if` 子句。表达式为元组时，须用圆括号将它括起。

```pycon
>>> vec = [-4, -2, 0, 2, 4]
>>> [x * 2 for x in vec]
[-8, -4, 0, 4, 8]
>>> [x for x in vec if x >= 0]
[0, 2, 4]
>>> [abs(x) for x in vec]
[4, 2, 0, 2, 4]
>>> [(x, x**2) for x in range(6)]
[(0, 0), (1, 1), (2, 4), (3, 9), (4, 16), (5, 25)]
```

多个子句的次序与展开成循环后的次序相同。例如，下面的推导式等价于紧随其后的程序。

```pycon
>>> [(x, y) for x in [1,2,3] for y in [3,1,4] if x != y]
[(1, 3), (1, 4), (2, 3), (2, 1), (2, 4), (3, 1), (3, 4)]
```

```python
combs = []
for x in [1, 2, 3]:
    for y in [3, 1, 4]:
        if x != y:
            combs.append((x, y))
print(combs)
```

<a id="section-3"></a>

## 6.3. 字典

字典的主要操作是通过键存储值和根据键提取值。键在同一个字典中必须唯一。给已有的键赋值会替换旧值。`del` 可以删除键值对。

```pycon
>>> tel = {'jack': 4098, 'sape': 4139}
>>> tel['guido'] = 4127
>>> tel['jack']
4098
>>> del tel['sape']
>>> sorted(tel)
['guido', 'jack']
>>> 'jack' in tel
True
>>> print(tel.get('irv'))
None
```

通过下标 `d[key]` 提取不存在的键会引发 `KeyError`。`d.get(key, default)` 在这种情况下返回默认值，省略默认值时返回 `None`。用 `in` 可以判断一个键是否存在，即使其对应的值本身就是 `None`。

统计每个值出现的次数时，可以把缺失键的默认计数设为零。直接遍历字典会取得键，`items()` 同时给出键和值。若要求固定顺序，可以像下例一样对键排序。

```python
counts = {}
for letter in "abracadabra":
    counts[letter] = counts.get(letter, 0) + 1
for key in sorted(counts):
    print(key, counts[key])
```

<a id="section-4"></a>

## 6.4. 集合

集合由不重复的元素组成，常用于成员检测和消除重复项。集合还支持并集、交集、差集和对称差集等数学运算。创建空集合必须使用 `set()`，因为 `{}` 创建的是空字典。

```pycon
>>> a = set("abracadabra")
>>> b = set("alacazam")
>>> sorted(a)
['a', 'b', 'c', 'd', 'r']
>>> sorted(a - b)
['b', 'd', 'r']
>>> sorted(a & b)
['a', 'c']
>>> sorted(a | b)
['a', 'b', 'c', 'd', 'l', 'm', 'r', 'z']
>>> sorted(a ^ b)
['b', 'd', 'l', 'm', 'r', 'z']
```

集合没有位置索引。这里用 `sorted` 将每个结果按字母顺序列出。`a ^ b` 包含恰好出现在其中一个集合中的元素。

<a id="section-5"></a>

## 6.5. 嵌套列表

列表推导式中的初始表达式可以是任意表达式，包括另一个列表推导式。下例把三个长度为 4 的列表组成一个矩阵，再交换它的行和列。

```python
matrix = [
    [1, 2, 3, 4],
    [5, 6, 7, 8],
    [9, 10, 11, 12]
]
transposed = [[row[i] for row in matrix] for i in range(4)]
print(transposed)
print(list(zip(*matrix)))
```

```text
[[1, 5, 9], [2, 6, 10], [3, 7, 11], [4, 8, 12]]
[(1, 5, 9), (2, 6, 10), (3, 7, 11), (4, 8, 12)]
```

每取一个列号 `i`，内层推导式就从每行取出第 `i` 项。`zip(*matrix)` 把各行[解包成实参](python-functions.zh_CN.md#section-5)，每次返回由同一列的元素组成的元组。若各行长度不同，`zip` 在最短的一行耗尽时停止。

创建零矩阵时，`[[0] * 4] * 3` 中的三行都引用同一列表。`[[0] * 4 for i in range(3)]` 则为每一行创建独立的列表。复制现有矩阵中的每一行可以用 `[row[:] for row in matrix]`。
