# 3. 数据模型

<a id="section-1"></a>

## 3.1. 对象、值与类型

对象是 Python 中对数据的抽象。Python 程序中的所有数据都由对象或对象间的关系表示。

每个对象都有标识、类型和值。对象一经创建，它的标识就不会改变。`is` 运算符比较两个对象的标识，`id()` 函数返回一个代表对象标识的整数。对象的类型决定该对象所支持的操作及其可能的取值。内置函数 `type()` 返回对象的类型，类型本身也是对象。

对象的值是否可以改变取决于它的类型。值可以改变的对象称为可变对象，创建后值就固定的对象称为不可变对象。容器的可变性只涉及它所直接引用的对象。

```python
a = [2]
b = a
c = a[:]
a[0] = 3
print(a is b, a == c)  # True False
```

对于可变对象，同一性与相等性回答不同的问题。两个独立的列表显示式创建两个对象，即使其中各项对应相等，它们的标识也不同。用 `is None` 判断结果缺失，用 `== 0` 判断数值是否为零。数值相等的对象不要求具有相同的标识。

<a id="section-2"></a>

## 3.2. 标准类型层次

`None` 是没有显式结果的函数的返回值。布尔值为 `True` 和 `False`。整数支持精确的整型运算。浮点数用有限精度表示，复数由实部和虚部组成。

**序列**　序列是以非负整数为下标的有限有序集合。长度为 `n` 的序列的下标为 `0` 到 `n-1`。负下标加上序列长度后解释。例如 `a[-2]` 与 `a[n-2]` 表示同一项。字符串、字节串、元组和范围不可变，列表可变。

**映射**　`a[k]` 在映射 `a` 中选取键为 `k` 的项，可作为表达式，也可作为赋值或 `del` 语句的目标。字典是内置的映射类型。

**集合**　集合由互不重复的可哈希对象组成。元素没有位置下标。集合支持迭代、成员检测、交、并、差和对称差运算。

| 对象 | `x in obj` 的含义 | `obj[0]` 的结果 |
| --- | --- | --- |
| `"ab"` | 查找子串 | `"a"` |
| `b"ab"` | 在二进制数据中查找 | `97` |
| `[4, 5]` | 与各元素比较 | `4` |
| `{0: "a"}` | 检查键 | `"a"` |
| `{4, 5}` | 检查集合成员 | `TypeError` |

**可调用对象**　函数、类、绑定方法及定义了 `__call__` 的实例都可以出现在调用运算符的左边。函数体中出现 `yield` 时，调用先创建生成器，函数体延迟到生成器开始迭代时执行。类的调用通常创建并初始化实例。

**模块**　每个模块都有自己的全局命名空间。将模块作为实参传递时，实参与形参引用同一个模块对象。`module.name` 读取模块中的属性，名称解析规则见[导入系统](python-10-modules.zh_CN.md)。

<a id="section-3"></a>

## 3.3. 容器与引用

重复序列时，每个位置引用原对象。用重复运算构造多行列表时，同一行的修改会通过其他引用可见。需要独立的行时，每次迭代都应创建新对象。

```python
a = [[0] * 2] * 3
b = [[0] * 2 for i in range(3)]
a[0][1] = b[0][1] = 5
print(a[2][1], b[2][1])  # 5 0
```

元组的各个位置不能重新赋值，但仍可通过某一项的方法修改该项。只复制最外层列表，也会保留对原有各行的引用。

```python
rows = [[1], [2]]
shallow = rows[:]
separate = [r[:] for r in rows]
pair = (rows[0], rows[1])
pair[0].append(3)
print(shallow[0], separate[0])  # [1, 3] [1]
print(rows[0] is pair[0])       # True
```

`separate` 中每行都是副本，修改行长或替换行内元素不会影响原行。若行内元素本身可变，下一层对象仍由两行共享。

<a id="section-4"></a>

## 3.4. 实例与特殊方法

调用类会创建实例。初始化方法 `__init__` 接受新实例和调用时的实参。通过实例获取在类中定义的普通方法时，实例自动成为第一个实参。`len(x)` 和 `x[i]` 分别通过类型的长度和下标操作实现。

```python
class Row:
    def __init__(self, data):
        self.data = data
    def __len__(self):
        return len(self.data)
    def __getitem__(self, i):
        return self.data[i]

row = Row([4, 9])
print(len(row), row[1])  # 2 9
```

**参见**　[内置类型](python-12-methods.zh_CN.md)列出容器的操作及其返回值。[执行模型](python-04-scope.zh_CN.md)说明名称的作用域。

读取 `row.data` 得到初始化时赋给实例的属性。读取 `row.__getitem__` 得到绑定方法。保存方法时会保留接收者，因此执行 `get = row.__getitem__` 后再调用 `get(1)`，操作对象仍是 `row`。实例及其类上都查不到所需属性时，通常引发 `AttributeError`。

特殊方法把内置语法对应到类型定义的操作。下表中的 `obj` 是该类的实例。调用运算符可以有任意多个实参。下标运算中的 `key` 可以是整数，也可以是映射使用的其他键。

| 操作 | 在类中定义 | 结果或作用 |
| --- | --- | --- |
| `str(obj)` | `__str__(self)` | 供显示的字符串 |
| `repr(obj)` | `__repr__(self)` | 对象的文本表示 |
| `bool(obj)` | `__bool__(self)` | 真值 |
| `len(obj)` | `__len__(self)` | 非负整数长度 |
| `obj[key]` | `__getitem__(self, key)` | 与键关联的值 |
| `x in obj` | `__contains__(self, x)` | 成员检测 |
| `obj(x)` | `__call__(self, x)` | 调用结果 |
| `obj == x` | `__eq__(self, x)` | 相等比较 |
| `obj < x` | `__lt__(self, x)` | 顺序比较 |
| `obj + x` | `__add__(self, x)` | 加法结果 |

```python
class Band:
    def __init__(self, lo, hi):
        self.lo = lo
        self.hi = hi
    def __contains__(self, x):
        return self.lo <= x <= self.hi
    def __call__(self, x):
        return min(self.hi, max(self.lo, x))
    def __repr__(self):
        return "Band({}, {})".format(self.lo, self.hi)

b = Band(950, 1050)
print(repr(b))         # Band(950, 1050)
print(945 in b)        # False
print(b(945), b(980))  # 950 980
```

两种操作使用同一对边界，前者回答读数是否合格，后者返回最近的区间内数值。`b(945)` 中的 `self` 由解释器提供，调用者只提供 `x`。

<a id="section-5"></a>

## 3.5. 可哈希对象

用作字典键或集合元素的对象必须可哈希。在键的存活期间，哈希值必须保持稳定，比较相等的键必须给出相同的哈希值。列表可以原地修改，不能直接作为键。表示一个固定坐标时，可用一对整数构成的元组。

```python
counts = {}
for point in [(1, 2), (1, 3), (1, 2)]:
    counts[point] = counts.get(point, 0) + 1
print(counts[(1, 2)])  # 2
```

散列值先缩小候选键的范围，是否为同一个键还要按相等关系判断。例如 `1` 和 `1.0` 相等。把它们依次用于一个字典的赋值时，后一条记录替换前一条。若键还要区分数据的来源，可以把来源和数值组成二元组。

```python
counts = {1: "first"}
counts[1.0] = "second"
print(len(counts), counts[1])
by_source = {("A", 1): 8, ("B", 1): 7}
print(by_source["B", 1])
```

第一行输出 `1 second`。第二个字典中两个键的首项不同，各占一项。下标中两个表达式以逗号分开，形成一个元组键，详见[表达式列表](python-05-expressions.zh_CN.md#section-9)。

<a id="section-6"></a>

## 3.6. 迭代协议

`iter(obj)` 取得一个迭代器。每次 `next(it)` 消耗一个值。迭代器耗尽后，`next` 引发 `StopIteration`。普通列表可以多次提供新的迭代器，共享的迭代器则只有一个当前位置。

```python
values = [4, 5, 6]
it = iter(values)
print(next(it))    # 4
print(list(it))    # [5, 6]
print(list(it))    # []
print(values)      # [4, 5, 6]
```

使用迭代器时可以提前停止。例如，`any(it)` 读到第一个真值就返回，下一次读取从该项之后开始。用 `break` 离开循环也有相同的效果。把同一迭代器赋给另一个名称，两个名称就共享这一进度。

<a id="section-7"></a>

## 3.7. 对象的生存期

`del x` 删除名称的绑定。若列表、字典、局部变量或闭包仍引用该对象，它就仍可访问。丢失最后一个引用也不保证立即释放对象占用的存储空间。分配失败的处理见[减少峰值内存](python-memory.zh_CN.md)。

对象的生存期还可能超过构造它的函数调用。返回一个绑定方法，就连同这个方法的接收者一起保留下来。返回一个尚未结束的生成器，它还要保留下一次恢复所需的局部对象。对程序占用空间而言，能否由仍然存活的对象访问一份大表，往往比表在哪一行创建更重要。详见[减少峰值内存](python-memory.zh_CN.md)。

<a id="section-8"></a>

## 3.8. 自定义迭代器

可迭代对象的 `__iter__` 返回一个迭代器。迭代器本身的 `__iter__` 返回自身。每次调用 `__next__`，它返回下一项或者引发 `StopIteration`。一旦报告耗尽，再请求下一项仍应报告耗尽。

```python
class Countdown:
    def __init__(self, n):
        self.n = n
    def __iter__(self):
        return self
    def __next__(self):
        if self.n <= 0:
            raise StopIteration
        n = self.n
        self.n -= 1
        return n

it = Countdown(3)
print(iter(it) is it)  # True
print(next(it))        # 3
print(list(it))        # [2, 1]
print(list(it))        # []
```

若希望每次 `for` 都从相同起点开始，可将起始值保存在另一个对象中，让它的 `__iter__` 在每次调用时新建一个 `Countdown`。同理，两个独立的循环可以分别调用同一个[生成器函数](python-08-functions.zh_CN.md#section-6)来取得独立的迭代器。

<a id="section-9"></a>

## 3.9. 数值运算的操作数次序

实现 `__add__` 时，实例接收左操作数，右操作数作为第二个参数传入。确定结果的类型是方法的职责。以下把整数视作以毫秒为单位的增量，返回新的时刻对象，保留原时刻。

```python
class Instant:
    def __init__(self, ms):
        self.ms = ms
    def __add__(self, delta):
        return Instant(self.ms + delta)
    def __radd__(self, delta):
        return self + delta

start = Instant(900)
end = start + 25
print(start.ms, end.ms)  # 900 925
```

反向表达式 `25 + start` 引发 `TypeError`。计算器上的加法运算不会再尝试调用右操作数的 `__radd__` 方法。
