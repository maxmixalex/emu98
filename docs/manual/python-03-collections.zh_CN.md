# 3. 数据模型

<a id="section-1"></a>

## 3.1. 对象、值与类型

*对象*是 Python 中对数据的抽象。 Python 程序中的所有数据都是由对象或对象间关系来表示的。甚至代码本身也是由对象来表示的。

每个对象都有相应的标识号、类型和值。一个对象被创建后它的*标识号*就绝不会改变；你可以将其理解为该对象在内存中的地址。 [`is`](python-05-expressions.zh_CN.md#section-4) 运算符比较两个对象的标识号是否相同；[`id()`](python-11-builtins.zh_CN.md#api-id) 函数返回一个代表其标识号的整数。

对象的类型决定该对象所支持的操作 (例如 "对象是否有长度属性？") 并且定义了该类型的对象可能的取值。[`type()`](python-11-builtins.zh_CN.md#api-type) 函数能返回一个对象的类型 (类型本身也是对象)。与编号一样，一个对象的类型也是不可改变的。

有些对象的*值*可以改变。值可以改变的对象被称为*可变对象*；值不可以改变的对象就被称为*不可变对象*。(一个不可变容器对象如果包含对可变对象的引用，当后者的值改变时，前者的值也会改变；但是该容器仍属于不可变对象，因为它所包含的对象集是不会改变的。因此，不可变并不严格等同于值不能改变，实际含义要更微妙。) 一个对象的可变性是由其类型决定的；例如，数字、字符串和元组是不可变的，而字典和列表是可变的。

```python
a = [2]
b = a
c = a[:]
a[0] = 3
print(a is b, a == c)  # True False
```

类型会影响对象行为的几乎所有方面。甚至对象标识号的重要性也在某种程度上受到影响：对于不可变类型，计算新值的操作实际上可能返回一个指向具有相同类型和值的任何现存对象的引用，而对于可变对象来说这是不允许的。例如在 `a = 1; b = 1` 之后，*`a`* 和 *`b`* 可能会也可能不会指向同一个值为一的对象。这是因为 [`int`](python-11-builtins.zh_CN.md#api-int) 是不可变对象，因此对 `1` 的引用可以被重用。此行为依赖于所使用的具体实现，因此不应该依赖它，而在使用对象标识测试时需要注意。不过，在 `c = []; d = []` 之后，*`c`* 和 *`d`* 保证会指向两个不同的、独特的、新创建的空列表。 (注意 `e = f = []` 会将*同一个*对象同时赋值给 *`e`* 和 *`f`*。)

<a id="section-2"></a>

## 3.2. 标准类型层次

**None**

此类型只有一种取值。是一个具有此值的单独对象。此对象通过内置名称 `None` 访问。在许多情况下它被用来表示空值，例如未显式指明返回值的函数将返回 None。它的逻辑值为假。

**Ellipsis**

此类型只有一种取值。是一个具有此值的单独对象。此对象通过字面值 `...` 或内置名称 `Ellipsis` 访问。它的逻辑值为真。

**数值**

布尔值为 [`True`](python-12-constants.zh_CN.md#api-True) 和 [`False`](python-12-constants.zh_CN.md#api-False)。整数支持精确的整型运算。浮点数用有限精度表示，复数由实部和虚部组成。

**序列**

这些代表以非负数为索引的有限有序集合。内置函数 [`len()`](python-11-builtins.zh_CN.md#api-len) 将返回序列的项数。当序列的长度为 *`n`* 时，索引集合将包含数字 0, 1, ..., *`n`*-1。 `a[i]` 是选择序列 *`a`* 中的第 *`i`* 项。某些序列，包括内置的序列，可通过加上序列长度来解读负下标值。例如，`a[-2]` 等价于 `a[n-2]`，即长度为 `n` 的 a 序列的倒数第二项。

结果值必须是一个小于序列中条目数的非负整数。如果不是，则会引发 [`IndexError`](python-12-types-exceptions.zh_CN.md#api-IndexError)。

序列还支持切片: `a[start:stop]` 是选择索引为 *`k`* 使得 *`start`* `<=` *`k`* `<` *`stop`* 的所有条目。当用作表达式时，切片就是一个相同类型的新序列。以上有关下标负值的注释也适用于切片位置的负值。请注意如果切片位置小于零或大于序列长度并不会引发错误。

如果缺少 *`start`* 或为 [`None`](python-12-constants.zh_CN.md#api-None)，切片行为相当于 *`start`* 为零。如果缺少 *`stop`* 或为 `None`，切片行为相当于 *`stop`* 等于序列的长度。

**不可变序列**

不可变序列类型的对象一旦创建就不能再改变。(如果对象包含对其他对象的引用，其中的可变对象就是可以改变的；但是，一个不可变对象所直接引用的对象集是不能改变的。)

字符串 ([`str`](python-11-builtins.zh_CN.md#api-str)) 是字符的序列。Python 没有专门的字符类型，每个字符都用一个长度为 1 的字符串对象来表示。计算器以单字节为单位索引字符串，字符编码范围为 0 至 255。

一个 [`tuple`](python-11-builtins.zh_CN.md#api-tuple) 中的条目可以是任意 Python 对象。包含两个或以上条目的元组由逗号分隔的表达式构成。只有一个条目的元组 (通常称为'单项元组') 可通过在表达式后加一个逗号来构成 (一个表达式本身不能创建为元组，因为圆括号要用来设置表达式分组)。一个空元组可通过一对内容为空的圆括号创建。

一个 [`bytes`](python-11-builtins.zh_CN.md#api-bytes) 对象是不可变的数组。其中的条目是 8 比特位的字节，以取值范围 0 <= x < 256 内的整数表示。字节串字面值 (如 `b'abc'`) 和内置的 `bytes()` 构造器可被用来创建字节串对象。

**可变序列**

可变序列在被创建后仍可被改变。下标和切片标注可被用作赋值和 [`del`](python-06-statements.zh_CN.md#section-3) (删除) 语句的目标。

列表中的条目可以是任意 Python 对象。列表由用方括号括起并由逗号分隔的多个表达式构成。(注意创建长度为 0 或 1 的列表无需使用特殊规则。)

**集合类型**

此类对象表示由不重复且不可变对象组成的无序且有限的集合。因此它们不能通过下标来索引。但是它们可被迭代，也可用内置函数 [`len()`](python-11-builtins.zh_CN.md#api-len) 返回集合中的条目数。集合常见的用处是快速成员检测，去除序列中的重复项，以及进行交、并、差和对称差等数学运算。

对于集合元素所采用的不可变规则与字典的键相同。注意数字类型遵循正常的数字比较规则: 如果两个数字相等 (例如 `1` 和 `1.0`)，则同一集合中只能包含其中一个。

[`set`](python-11-builtins.zh_CN.md#api-set) 对象表示可变集合。它们可通过内置的 `set()` 构造器创建，并且创建之后可以通过方法进行修改，例如 `add()`。

**映射**

此类对象表示由任意索引集合所索引的对象的集合。通过下标 `a[k]` 可在映射 `a` 中选择索引为 `k` 的条目；这可以在表达式中使用，也可作为赋值或 [`del`](python-06-statements.zh_CN.md#section-3) 语句的目标。内置函数 [`len()`](python-11-builtins.zh_CN.md#api-len) 可返回一个映射中的条目数。

**字典**

此类对象表示由几乎任意值作为索引的有限个对象的集合。不可作为键的值类型只有包含列表或字典或其他可变类型，通过值而非对象编号进行比较的值，其原因在于高效的字典实现需要使用键的哈希值以保持一致性。用作键的数字类型遵循正常的数字比较规则: 如果两个数字相等 (例如 `1` 和 `1.0`) 则它们均可用来索引同一个字典条目。

字典是可变对象。参见[字典显示式](python-05-expressions.zh_CN.md#section-1)。

| 对象 | `x in obj` 的含义 | `obj[0]` 的结果 |
| --- | --- | --- |
| `"ab"` | 查找子串 | `"a"` |
| `b"ab"` | 在二进制数据中查找 | `97` |
| `[4, 5]` | 与各元素比较 | `4` |
| `{0: "a"}` | 检查键 | `"a"` |
| `{4, 5}` | 检查集合成员 | `TypeError` |

**可调用对象**　函数、类、绑定方法及定义了 `__call__` 的实例都可以出现在调用运算符的左边。函数体中出现 [`yield`](python-06-statements.zh_CN.md#section-6) 时，调用先创建生成器，函数体延迟到生成器开始迭代时执行。类的调用通常创建并初始化实例。

**模块**　每个模块都有自己的全局命名空间。将模块作为实参传递时，实参与形参引用同一个模块对象。`module.name` 读取模块中的属性，名称解析规则见[导入系统](python-10-modules.zh_CN.md)。

<a id="section-3"></a>

## 3.3. 容器与引用

有些对象包含对其他对象的引用；它们被称为*容器*。容器的例子有元组、列表和字典等。这些引用是容器对象值的组成部分。在多数情况下，当谈论一个容器的值时，我们是指所包含对象的值而不是其编号；但是，当我们谈论一个容器的可变性时，则仅指其直接包含的对象的编号。因此，如果一个不可变容器 (例如元组) 包含对一个可变对象的引用，则当该可变对象被改变时容器的值也会改变。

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

读取 `row.data` 得到初始化时赋给实例的属性。读取 `row.__getitem__` 得到绑定方法。保存方法时会保留接收者，因此执行 `get = row.__getitem__` 后再调用 `get(1)`，操作对象仍是 `row`。实例及其类上都查不到所需属性时，通常引发 [`AttributeError`](python-12-types-exceptions.zh_CN.md#api-AttributeError)。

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

`iter(obj)` 取得一个迭代器。每次 `next(it)` 消耗一个值。迭代器耗尽后，[`next`](python-11-builtins.zh_CN.md#api-next) 引发 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration)。普通列表可以多次提供新的迭代器，共享的迭代器则只有一个当前位置。

```python
values = [4, 5, 6]
it = iter(values)
print(next(it))    # 4
print(list(it))    # [5, 6]
print(list(it))    # []
print(values)      # [4, 5, 6]
```

使用迭代器时可以提前停止。例如，`any(it)` 读到第一个真值就返回，下一次读取从该项之后开始。用 [`break`](python-06-statements.zh_CN.md#section-7) 离开循环也有相同的效果。把同一迭代器赋给另一个名称，两个名称就共享这一进度。

<a id="section-7"></a>

## 3.7. 对象的生存期

对象绝不会被显式地销毁；然而，当无法访问时它们可能会被作为垃圾回收。

`del x` 删除名称的绑定。若列表、字典、局部变量或闭包仍引用该对象，它就仍可访问。丢失最后一个引用也不保证立即释放对象占用的存储空间。分配失败的处理见[减少峰值内存](python-memory.zh_CN.md)。

对象的生存期还可能超过构造它的函数调用。返回一个绑定方法，就连同这个方法的接收者一起保留下来。返回一个尚未结束的生成器，它还要保留下一次恢复所需的局部对象。对程序占用空间而言，能否由仍然存活的对象访问一份大表，往往比表在哪一行创建更重要。详见[减少峰值内存](python-memory.zh_CN.md)。

<a id="section-8"></a>

## 3.8. 自定义迭代器

自定义可迭代对象的 `__iter__` 返回一个迭代器。迭代器本身的 `__iter__` 返回自身。每次调用 `__next__`，它返回下一项或者引发 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration)。一旦报告耗尽，再请求下一项仍应报告耗尽。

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

若希望每次 [`for`](python-07-flow.zh_CN.md#section-2) 都从相同起点开始，可将起始值保存在另一个对象中，让它的 `__iter__` 在每次调用时新建一个 `Countdown`。同理，两个独立的循环可以分别调用同一个[生成器函数](python-08-functions.zh_CN.md#section-6)来取得独立的迭代器。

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

反向表达式 `25 + start` 引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)。计算器上的加法运算不会再尝试调用右操作数的 `__radd__` 方法。
