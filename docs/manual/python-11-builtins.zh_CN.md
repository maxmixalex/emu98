# 内置函数

Python 解释器内置了下列函数和类型，使用时无须导入。本节按字母顺序列出各个名称。同一名称下的多个签名表示不同的调用形式。方括号内的实参可以省略。实例方法见[内置类型](python-12-methods.zh_CN.md)。

查找名称时，局部名和全局名优先于同名的内置对象。执行 `sum = 4` 之后，`sum([1, 2])` 尝试调用整数 4。此时仍可在 `import builtins` 后调用 `builtins.sum([1, 2])`。详见[名称解析](python-04-scope.zh_CN.md#section-3)。

| [`__import__`](python-11-builtins.zh_CN.md#api-__import__) | [dict](python-11-builtins.zh_CN.md#api-dict) | [id](python-11-builtins.zh_CN.md#api-id) | [min](python-11-builtins.zh_CN.md#api-min) | [set](python-11-builtins.zh_CN.md#api-set) |
| --- | --- | --- | --- | --- |
| [abs](python-11-builtins.zh_CN.md#api-abs) | [dir](python-11-builtins.zh_CN.md#api-dir) | [input](python-11-builtins.zh_CN.md#api-input) | [next](python-11-builtins.zh_CN.md#api-next) | [setattr](python-11-builtins.zh_CN.md#api-setattr) |
| [all](python-11-builtins.zh_CN.md#api-all) | [divmod](python-11-builtins.zh_CN.md#api-divmod) | [int](python-11-builtins.zh_CN.md#api-int) | [object](python-11-builtins.zh_CN.md#api-object) | [slice](python-11-builtins.zh_CN.md#api-slice) |
| [any](python-11-builtins.zh_CN.md#api-any) | [eval](python-11-builtins.zh_CN.md#api-eval) | [isinstance](python-11-builtins.zh_CN.md#api-isinstance) | [oct](python-11-builtins.zh_CN.md#api-oct) | [sorted](python-11-builtins.zh_CN.md#api-sorted) |
| [bin](python-11-builtins.zh_CN.md#api-bin) | [exec](python-11-builtins.zh_CN.md#api-exec) | [issubclass](python-11-builtins.zh_CN.md#api-issubclass) | [open](python-11-builtins.zh_CN.md#api-open) | [staticmethod](python-11-builtins.zh_CN.md#api-staticmethod) |
| [bool](python-11-builtins.zh_CN.md#api-bool) | [float](python-11-builtins.zh_CN.md#api-float) | [iter](python-11-builtins.zh_CN.md#api-iter) | [ord](python-11-builtins.zh_CN.md#api-ord) | [str](python-11-builtins.zh_CN.md#api-str) |
| [bytes](python-11-builtins.zh_CN.md#api-bytes) | [getattr](python-11-builtins.zh_CN.md#api-getattr) | [len](python-11-builtins.zh_CN.md#api-len) | [pow](python-11-builtins.zh_CN.md#api-pow) | [sum](python-11-builtins.zh_CN.md#api-sum) |
| [callable](python-11-builtins.zh_CN.md#api-callable) | [globals](python-11-builtins.zh_CN.md#api-globals) | [list](python-11-builtins.zh_CN.md#api-list) | [print](python-11-builtins.zh_CN.md#api-print) | [super](python-11-builtins.zh_CN.md#api-super) |
| [chr](python-11-builtins.zh_CN.md#api-chr) | [hasattr](python-11-builtins.zh_CN.md#api-hasattr) | [locals](python-11-builtins.zh_CN.md#api-locals) | [range](python-11-builtins.zh_CN.md#api-range) | [tuple](python-11-builtins.zh_CN.md#api-tuple) |
| [classmethod](python-11-builtins.zh_CN.md#api-classmethod) | [hash](python-11-builtins.zh_CN.md#api-hash) | [map](python-11-builtins.zh_CN.md#api-map) | [repr](python-11-builtins.zh_CN.md#api-repr) | [type](python-11-builtins.zh_CN.md#api-type) |
| [complex](python-11-builtins.zh_CN.md#api-complex) | [hex](python-11-builtins.zh_CN.md#api-hex) | [max](python-11-builtins.zh_CN.md#api-max) | [round](python-11-builtins.zh_CN.md#api-round) | [zip](python-11-builtins.zh_CN.md#api-zip) |

<a id="section-1"></a>

## A 至 F

<a id="api-abs"></a>

`abs(x)`

返回一个数字的绝对值。参数可以是整数、浮点数或复数。如果参数是一个复数，则返回它的模。

```pycon
>>> abs(-12)
12
>>> abs(3 + 4j)
5.0
```

<a id="api-all"></a>

`all(iterable)`

如果 `iterable` 的所有元素均为真值（或可迭代对象为空）则返回 `True`。等价于以下定义。

```python
def all(iterable):
    for element in iterable:
        if not element:
            return False
    return True
```

若序列还须非空，可写成 `bool(data) and all(x > 0 for x in data)`。迭代器本身的真值不能用来判断它是否已耗尽。

<a id="api-any"></a>

`any(iterable)`

如果 `iterable` 的任一元素为真值则返回 `True`。如果可迭代对象为空，返回 `False`。等价于以下定义。

```python
def any(iterable):
    for element in iterable:
        if element:
            return True
    return False
```

`all` 和 `any` 都会把迭代器推进到足以确定结果的那一项之后。若后续某一项求值时会引发异常，提前确定结果就能跳过该项。

```python
it = iter([0, 0, 4, 9])
print(any(it), next(it))  # True 9
print(all([]), any([]))   # True False
```

<a id="api-bin"></a>

`bin(n)`

返回以 `0b` 开头的二进制整数字符串。负号位于前缀之前。

```pycon
>>> bin(3)
'0b11'
>>> bin(-10)
'-0b1010'
```

`bin(-5)` 为 `"-0b101"`。要查看有符号数的低八位，先用掩码截取。`bin(-5 & 255)` 为 `"0b11111011"`。转换时不会在正数前自动补零到固定宽度。

<a id="api-bool"></a>

`bool([x])`

返回布尔值，即 `True` 或 `False` 中的一个。其参数按通常的[真值检测](python-12-methods.zh_CN.md#section-1)规则转换。参数为假或省略时返回 `False`，否则返回 `True`。

`"0"` 和 `"False"` 都是非空字符串，转换结果均为 `True`。从键盘读入数值标志时，先把文本转换为整数再判断，或直接将文本与 `"1"` 比较。

<a id="api-bytes"></a>

`bytes()`

返回空字节串 `b""`。`len(bytes())` 为零。

`bytes(source)`

从字节值序列构造不可变字节串。整数参数指定零字节的数量。

字节值超出范围时引发 `ValueError`。要将高、低两个字节合并成整数，将生成的字节串传给 [int.from_bytes](python-12-methods.zh_CN.md#api-int.from_bytes)。

`bytes(3)` 的内容为三个零字节，`bytes([3])` 的内容为单个值为 3 的字节。字节值的范围为 0 至 255。

`bytes(text, encoding)`

把文本转换成字节串。例如 `bytes("AB", "utf-8")` 得到 `b"AB"`。在本机的字符串类型上没有 `encode` 方法。详见[字节与整数](python-12-methods.zh_CN.md#section-7)。

<a id="api-callable"></a>

`callable(obj)`

如果 `obj` 可调用则返回 `True`，否则返回 `False`。即使返回 `True`，使用不合适的实参调用时仍可能失败。

`callable(int)` 为真，`callable(3)` 为假。`items.append` 这样的绑定方法可调用。写为 `items.append(x)` 就会立即修改列表，并产生不可调用的结果 `None`。

<a id="api-chr"></a>

`chr(i)`

返回编码为 `i` 的单个字符组成的字符串。这是 [ord](python-11-builtins.zh_CN.md#api-ord) 的逆操作。

计算器接受的编码范围为 0 至 255，超出此范围引发 `ValueError`。其中可打印 ASCII 字符的范围为 32 至 126。

```pycon
>>> chr(97)
'a'
>>> ord('7')
55
>>> int('7')
7
```

<a id="api-classmethod"></a>

`classmethod(function)`

把一个方法封装成类方法。类方法的第一个隐式实参是类。

通过实例访问时也会传入该实例的类。类方法常用来提供另一种构造方式。下例按秒接收输入，按分钟保存。通过子类调用时，`cls` 指向相应的子类。

```python
class Interval:
    def __init__(self, minutes):
        self.minutes = minutes

    @classmethod
    def seconds(cls, n):
        return cls(n / 60)

print(Interval.seconds(90).minutes)  # 1.5
```

<a id="api-complex"></a>

`complex()`

返回复数零。`complex() == 0j` 为真。

`complex(string)`

解析复数字符串。`complex("3j")` 的实部为 `0.0`，虚部为 `3.0`。若给出了字串，不能再指定虚部。

`complex(real[, imag])`

由实部和虚部构造复数。省略的虚部为零。

`complex(3, -4)` 等于 `3 - 4j`。复数支持算术运算和相等比较。顺序比较引发 `TypeError`。按模排序可用 `sorted(values, key=abs)`。

<a id="api-dict"></a>

`dict([source], **kwargs)`

从映射或可迭代对象创建新字典。若传入的是键值对序列，每一项必须恰好包含两个元素。第一个元素用作键，第二个元素用作值。若同一个键出现多次，则保留最后一个值。

给出关键字实参时，在处理完位置实参后再将这些条目加入字典。关键字的名称用作字符串键，已有同名键时改写原值。

```pycon
>>> dict([('x', 1)], x=2)
{'x': 2}
>>> dict([('x', 1), ('x', 4)])
{'x': 4}
```

<a id="api-dir"></a>

`dir([obj])`

如果没有实参，则返回当前局部作用域中的名称列表。如果有实参，则尝试返回该对象的有效属性列表。

结果是字符串列表。用 `"sqrt" in dir(math)` 判断列表中是否有某个成员名。列出函数名不代表该函数接受任意调用形式。已知属性名时，可用 `getattr` 取值。

<a id="api-divmod"></a>

`divmod(a, b)`

接受两个非复数参数，返回由商和余数组成的数对。对整数，结果等于 `(a // b, a % b)`。除数为零时引发 `ZeroDivisionError`。

执行 `q, r = divmod(a, b)` 后，满足 `a == b*q + r`。当 `b > 0` 时，余数非负且小于 `b`。例如 `divmod(-1, 60)` 得到 `(-1, 59)`，表示零点前一秒位于前一分钟的第 59 秒。

实数参数可以包含浮点数。`divmod(3.5, 1.5)` 的商为 2，余数为 0.5。复数参数引发 `TypeError`。

<a id="api-eval"></a>

`eval(expression[, globals[, locals]])`

将字符串 `expression` 解析为 Python 表达式列表，在指定的全局和局部命名空间中求值，返回所得的值。语句的执行见 [exec](python-11-builtins.zh_CN.md#api-exec)。

输入按 Python 源码处理，算术、名称查找和函数调用均按通常规则执行。`eval("2 + 3")` 返回 5。`"x = 3"` 是赋值语句，在这里引发 `SyntaxError`。读取数值时，`int` 和 `float` 可解析数字文本，不会执行任意表达式。

给出 `globals` 时，用该字典解析全局名称。省略 `locals` 时，局部查找也在同一字典中进行。若两个字典都给出，先查 `locals`。例如 `eval("v+1", {"v": 4}, {"v": 7})` 返回 8。参数的作用域只对这次求值有效。参见[表达式输入](python-toplevel.zh_CN.md#section-4)。

<a id="api-exec"></a>

`exec(source[, globals[, locals]])`

将字符串 `source` 解析为一组 Python 语句并执行。若语法有效，则执行完毕后返回 `None`。

返回值不包含表达式语句求出的结果。若需要输出，在字符串内写入 `print`。`exec` 与 `eval` 都在运行时编译传入的文本，因此外围处理器可以捕获该文本中的语法错误。

```python
exec("print(6 * 7)")
try:
    eval("x = 3")
except SyntaxError:
    print("statement")
```

可选的两个字典与 `eval` 的参数含义相同。模块级赋值写入局部字典。在同一字典里定义函数和它引用的全局变量时，将这个字典作为唯一的命名空间参数传入。

<a id="api-float"></a>

`float()`

返回浮点数 `0.0`。

`float(x)`

将数或十进制字符串转换成浮点数。`float("1e-3")` 近似等于 0.001。

`"12 cm"` 等不符合数值格式的字符串引发 `ValueError`。大整数转换为浮点数时可能损失低位精度。

还接受 `"inf"`、`"-inf"` 和 `"nan"`。超出浮点范围的十进制输入如 `"1e400"` 可产生正无穷。若 `lo` 和 `hi` 均为有限值，则 `lo <= x <= hi` 排除无穷和 NaN。

<a id="section-2"></a>

## G 至 M

<a id="api-getattr"></a>

`getattr(obj, name[, default])`

返回 `obj` 中名为 `name` 的属性值。`name` 必须是字符串。`getattr(x, "value")` 等价于 `x.value`。若找不到指定属性，且提供了 `default`，则返回该值。否则引发 `AttributeError`。

默认值只处理查找失败。例如 `f = getattr(math, "sqrt", None)` 查到属性后得到函数，随后调用 `f(-1)` 仍会引发 `ValueError`。若需区分属性缺失和属性值为 `None`，可用单独创建的 `object()` 作默认值。

<a id="api-globals"></a>

`globals()`

返回实现当前模块命名空间的字典。对于函数内的代码，这是在定义函数时设置的，无论函数在哪里被调用都保持不变。

在函数中，`globals()["rate"]` 取得模块中的 `rate`，即使函数另有名为 `rate` 的形参也是如此。给尚不存在的名称建立绑定时，显式的 [global](python-04-scope.zh_CN.md#section-3) 声明使赋值目标在源程序里一目了然。

<a id="api-hasattr"></a>

`hasattr(obj, name)`

如果字符串 `name` 是对象 `obj` 的属性名，则返回 `True`，否则返回 `False`。

属性名以字符串给出。查字典条目时使用成员检测。若 `d = {"x": 7}`，则 `"x" in d` 为真，而 `hasattr(d, "x")` 为假。

<a id="api-hash"></a>

`hash(obj)`

返回对象的哈希值。哈希值是整数，用于字典查找时快速比较键。对列表等不可哈希对象调用此函数会引发 `TypeError`。

相等的键必须给出相同的哈希值。两个不相等的键也可能给出相同的整数，因此是否指向同一条目仍由相等比较决定。用整数元组作为坐标键时可以同时保留两个分量。

<a id="api-hex"></a>

`hex(n)`

将整数转换为带 `0x` 前缀的小写十六进制字符串。

```pycon
>>> hex(255)
'0xff'
>>> hex(-42)
'-0x2a'
```

`hex(31)` 得到 `"0x1f"`。用 `int(text, 0)` 解析这段文本时，会根据前缀还原原整数。负数的负号放在前缀之前。

<a id="api-id"></a>

`id(obj)`

返回对象的标识值。该值是一个整数，在对象的生命周期中保证唯一且恒定。生命周期不重叠的两个对象可能具有相同的 `id`。

比较两个现存对象的标识时，可直接使用 `is` 运算符。

<a id="api-input"></a>

`input([prompt])`

先输出可选提示符，再读一行，返回去掉行尾换行符的字符串。要读整数可用 `int(input())`。

未输入字符就提交时返回 `""`。用空行结束数据输入时，在转换前先判断这个值。字符串 `"0"` 非空，输入后按 [[key:EXE]]，转换即得到一个正常的零读数。

提示框可完整显示 16 个字符。更长的提示只保留前 15 个字符，并在末尾显示 `~`。

<a id="api-int"></a>

`int()`

返回整数 `0`。

`int(x[, base])`

浮点数向零截断。字符串按指定进制解析，默认为十进制。`int("1f", 16)` 返回 31。无效数字引发 `ValueError`。

进制为零时，根据字符串前缀确定进制。进制必须按位置传入。`int("ff", base=16)` 引发 `TypeError`。

```python
print(int("0b1011", 0))   # 11
print(int("ff", 16))      # 255
print(int(-2.9))          # -2
```

允许数值前后有空白以及数字前有一个正号或负号。`int("  +7  ")` 返回 7。带小数点的字符串 `"7.0"` 和带分组符的 `"1_000"` 都引发 `ValueError`。以 0 为基数时，`int("0x10", 0)` 为 16。给已经是数值的实参指定基数，如 `int(9, 2)`，会引发 `TypeError`。

<a id="api-isinstance"></a>

`isinstance(obj, classinfo)`

如果 `obj` 是 `classinfo` 所表示的类或其直接或间接子类的实例，则返回 `True`，否则返回 `False`。

用类的元组可表示多个备选类型。例如 `isinstance(3, (int, float))` 为真。计算接受整数和浮点数两种表示时，可用这一判断检查输入。数字字符串仍需单独转换。

<a id="api-issubclass"></a>

`issubclass(cls, classinfo)`

如果 `cls` 是 `classinfo` 的直接或间接子类，则返回 `True`。类被视为其自身的子类。

第一个参数传类本身。`issubclass(IndexError, LookupError)` 为真。根据相同的继承关系，`except LookupError` 可以处理超出范围的列表下标。

<a id="api-iter"></a>

`iter(iterable)`

取得迭代器。对迭代器本身调用不使其回到起点。

对同一个列表分别调用会得到相互独立的迭代器。对生成器调用则共享生成器当前的位置。只取一项用 `next`，收集全部剩余项可把迭代器传给 `list`。

调用形式 `iter(callable, sentinel)` 在本机引发 `TypeError`。需读到某个终止值为止时，用循环逐次调用，遇到该值时执行 `break`。

<a id="api-len"></a>

`len(obj)`

返回对象的长度，即所含的元素个数。参数可以是字符串、字节串、元组、列表、`range` 等序列，也可以是字典或集合。

对生成器调用 `len` 会引发 `TypeError`。用 `sum(1 for x in it)` 统计迭代器剩余项数会消耗这些项。对字典取长度得到不同键的个数，对二维列表则得到行数。

<a id="api-list"></a>

`list([iterable])`

按迭代顺序创建新列表。对列表调用产生浅副本。

无参数时返回空列表。`list("AB")` 得到 `["A", "B"]`，`list(b"AB")` 得到 `[65, 66]`。输入为生成器时，构造过程会将其消耗至结束，并保存每个结果。

<a id="api-locals"></a>

`locals()`

返回解释器当前用于局部名称查找的字典。修改这个字典不会给普通函数的局部变量重新赋值。

在模块顶层，`locals() is globals()` 为真。在类体中，字典包含迄今已执行的类属性定义。在普通的模块级函数内，计算器返回模块字典，函数的形参和局部变量不会作为条目加入其中。

```python
level = 3
def report(level):
    twice = 2 * level
    print(level, twice)
    print(locals()["level"])

report(8)
```

函数体直接使用局部名称时显示 `8 16`。通过字典读到的是模块级的 `3`。要按名称列出本次调用的参数，可以显式地构造 `{"level": level, "twice": twice}`，或在 [Emu98 调试器](python-18-debug.zh_CN.md#section-2)中查看该次调用的帧。

<a id="api-map"></a>

`map(function, iterable, *others)`

返回一个迭代器，将 `function` 依次应用于 `iterable` 的每一项并产出结果。若传入额外的可迭代对象，`function` 必须接受同样数目的实参。每次从各个输入中各取一项，最短的输入耗尽时迭代结束。

函数调用发生在请求相应结果时。以下示例中，第一次调用 `next` 得到整数，第二次调用时才发生转换错误。

```python
data = map(int, ["7", "x"])
print(next(data))  # 7
try:
    next(data)
except ValueError:
    print("bad number")
```

<a id="api-max"></a>

`max(iterable)`

返回可迭代对象中的最大项。迭代器会被耗尽。若出现多个相等的最大值，返回首先遇到的那一项。输入为空且未提供 `default` 时引发 `ValueError`。

`max(a, b, *others, key=...)`

直接比较两个或更多个位置实参。`max(3, 8, 4)` 返回 8。用 `key` 指定比较前对各项调用的函数，例如 `max(-8, 4, key=abs)` 返回 −8。

`max(iterable, *, key=..., default=...)`

`key` 和 `default` 均为可选关键字实参。`key` 对每个元素产生用于比较的值，返回的仍是原元素。`default` 指定空输入的返回值。多个位置实参表示多个候选项时，可用 `key` 选择比较规则。

```python
print(max([-8, 2, 5], key=abs))  # -8
print(max([], default=0))        # 0
```

空输入的默认值直接返回，不传给 `key`。例如 `max([], key=abs, default=-3)` 返回 −3。按元素本身比较时应省略 `key`。传入 `key=None` 会尝试调用 `None` 并引发 `TypeError`。

<a id="api-min"></a>

`min(iterable)`

返回可迭代对象中的最小项。若最小值出现多次，返回第一次遇到的项。输入为空时，引发 `ValueError`。

`min(iterable, *, key=..., default=...)`

这两个关键字均可省略。`key` 接受一个元素并返回比较值。指定 `default` 后，输入为空时直接返回该值。`min([], default=None)` 因而能区分空序列和最小值为零的数值序列。

`min(a, b, *others, key=...)`

返回最小项。比较规则与 `max` 相同。

处理坐标对时，键函数可选取一个分量参与比较，而调用仍返回整个坐标对。默认值用于单个可迭代对象为空的情形。输入为空且未给出默认值时引发 `ValueError`。

```python
points = [(4, 2), (1, 9), (3, 5)]
print(min(points, key=lambda p: p[1]))  # (4, 2)
print(min([], default=None))            # None
```

<a id="section-3"></a>

## N 至 R

<a id="api-next"></a>

`next(iterator)`

调用 `iterator` 的 `__next__()` 方法取得下一项。若迭代器已耗尽，则引发 `StopIteration`。不接受第二个实参。

列表可迭代，但列表本身并非迭代器。先调用一次 `iter(values)`，后续持续使用该结果。对非空列表反复执行 `next(iter(values))`，每次都会取到首项。

需要在空输入时取一个备用值，可以只把 `next` 放在受保护的语句组中。这样即使迭代器返回的第一项为零或 `None`，也会保留这一项。

```python
def first(values, otherwise):
    it = iter(values)
    try:
        return next(it)
    except StopIteration:
        return otherwise

print(first([], 7), first([0], 7))  # 7 0
```

若传入的已经是迭代器，`iter` 返回它自身，这个函数将消耗它的第一项。列表则在每次调用时都提供一个新迭代器。

<a id="api-object"></a>

`object()`

返回一个新的基础对象。`object` 是所有类的最终基类。构造器不接受任何实参。

可以创建一个新对象，用它区分缺失条目和显式保存了 `None` 的条目。保留同一个引用，用同一性比较来判断。

```python
missing = object()
d = {"x": None}
print(d.get("x", missing) is missing)  # False
print(d.get("y", missing) is missing)  # True
```

<a id="api-oct"></a>

`oct(n)`

返回带 `0o` 前缀的八进制整数字符串。

```pycon
>>> oct(8)
'0o10'
>>> oct(-56)
'-0o70'
```

<a id="api-open"></a>

`open(name[, mode])`

此名称保留在内置命名空间中，但不提供文件流。无论 `A.py` 是否存在，`open("A.py")` 和 `open("A.py", "r")` 均返回 `None`。不能通过返回值判断文件是否存在。

从键盘读取文本用 [input](python-11-builtins.zh_CN.md#api-input)。固定数据可以存为源模块的变量，再用 [import](python-10-modules.zh_CN.md) 导入。参见[从文件取得一组数据](python-tio.zh_CN.md#section-4)。

<a id="api-ord"></a>

`ord(c)`

返回单字符字符串的整数编码，与 `chr` 相反。

例如 `ord("A")` 等于 65。遍历字节串时，各项已经是整数。若要取得 `b"AB"` 第一个字节的数值，直接用 `b"AB"[0]`。

也接受长度为 1 的字节串，如 `ord(b"A")` 为 65。

<a id="api-pow"></a>

`pow(x, y)`

返回 `x ** y`。传入第三个模数参数会引发 `NotImplementedError`。另见 [math](python-13-math.zh_CN.md) 中的浮点乘幂。

整数底数和非负整数指数得到整数结果。指数为负时需求倒数，因此 `pow(2, -3)` 为 `0.125`。用运算符书写负底数时加括号，如 `(-2) ** 2`。

<a id="api-print"></a>

`print(*objects, sep=" ", end="\n")`

将各个对象转换为文本，以 `sep` 分隔并在末尾追加 `end`。没有给出对象时只输出 `end`。

关键字实参 `sep` 和 `end` 使用字符串。函数返回 `None`。将行尾字符串设为空串，可以让下次调用接在同一行。下例最后一次调用在单位之后换行。

```python
print(3, 7, sep="/", end=" ")
print("runs")
```

输出为 `3/7 runs`。长行受 [SHELL 行长限制](python-shell.zh_CN.md#section-2)约束。

<a id="api-range"></a>

`range(stop)`

构造从 0 开始、每次增加 1 的整数序列。`stop` 不包含在内。`stop <= 0` 时序列为空。对象只保存确定序列的参数，逐项访问时计算对应值。

`range(start, stop[, step])`

返回整数范围。默认起点为 0，默认步长为 1。正步长时只含小于 stop 的值，负步长时只含大于 stop 的值。零步长引发 `ValueError`。

```python
print(list(range(5, 0, -2)))  # [5, 3, 1]
print(list(range(5, 0)))      # []
```

`range` 对象支持长度、下标和切片，切片结果仍是 `range`。参见[整数序列](python-12-methods.zh_CN.md#section-10)。

<a id="api-repr"></a>

`repr(obj)`

返回包含对象的可打印表示形式的字符串。字符串的表示保留定界引号和转义序列。

`print(repr("a\nb"))` 在一行内显示转义序列，`print("a\nb")` 则在两个字母之间输出换行符。比较输入时，用 `repr` 可以发现意外的制表符、换行符和空格。

<a id="api-round"></a>

`round(number[, ndigits])`

返回 `number` 舍入到小数点后 `ndigits` 位的值。省略 `ndigits` 时，返回最接近输入值的整数。若与两个整数距离相同，选取偶数。

整数实参即使在 `ndigits` 为负时也保持原值。浮点实参的负位数表示在小数点左侧舍入。

```pycon
>>> round(25, -1)
25
>>> round(25.0, -1)
20.0
>>> round(2.5), round(3.5)
(2, 4)
```

数值舍入和文本格式化对中点的处理不同。`round(1.25, 1)` 返回浮点数 `1.2`，`"{:.1f}".format(1.25)` 返回字符串 `"1.3"`。若显示值也用于后续计算，先舍入，再格式化所得的数值。

<a id="section-4"></a>

## S 至 Z

<a id="api-set"></a>

`set([iterable])`

构造只含互不相等的可哈希元素的集合。

空调用返回空集合。空花括号 `{}` 表示字典。按升序列出不重复的整数读数可用 `sorted(set(values))`。把列表作为集合元素会引发 `TypeError`。

<a id="api-setattr"></a>

`setattr(obj, name, value)`

与 [getattr](python-11-builtins.zh_CN.md#api-getattr) 相对应。将对象 `obj` 中名为 `name` 的属性设为 `value`。若对象允许，`name` 也可以是一个新属性名。

该操作返回 `None`。属性可写时，`setattr(point, "x", 4)` 的效果与 `point.x = 4` 相同。要修改键为字符串 `"x"` 的字典条目，应使用 `d["x"] = 4`。

<a id="api-slice"></a>

`slice`

切片下标的内置类型。通过[切片语法](python-05-expressions.zh_CN.md#section-2)使用，例如 `items[1:3]`。直接调用 `slice(3)`、`slice(1, 3)` 或 `slice(1, 3, 2)` 会引发 `TypeError`。

<a id="api-sorted"></a>

`sorted(iterable, *, key=None, reverse=False)`

根据 `iterable` 中的项返回一个新的已排序列表。`key` 指定由每一项提取比较键的函数，`reverse` 为真时按降序排列。

`key` 和 `reverse` 必须按关键字传入。传入第二个位置实参，如 `sorted([2, 1], None)`，会引发 `TypeError`。将两个整数降序排列可写成 `sorted([1, 2], reverse=True)`。

来源可以是任意可迭代对象。传入列表时原顺序保留，传入迭代器时则会消耗它。若两字段记录按第二项排序、相同时按第一项排序，可传入 `key=lambda row: (row[1], row[0])`。结果中保留原记录。

计算器的排序不保证稳定性。比较键相同的项可能交换位置。例如 `sorted([2, -2], key=abs)` 可得到 `[-2, 2]`。若须保留组内顺序，可在比较键后附加原下标。

```python
values = [2, -1, -2, 1]
order = sorted(range(len(values)),
               key=lambda i: (abs(values[i]), i))
print([values[i] for i in order])  # [-1, 1, 2, -2]
```

若要主键降序、同组内仍按原次序，数值主键可以取负，写作 `(-abs(values[i]), i)`。对整个二元组指定 `reverse=True` 会连下标次序也颠倒。

<a id="api-staticmethod"></a>

`staticmethod(function)`

将函数包装为静态方法，访问时不绑定实例或类。

无论通过类还是实例调用，静态方法使用相同的实参列表。下例的 `ok` 无须访问某个具体实例，也不依赖创建实例的类。

```python
class Reading:
    @staticmethod
    def ok(ms):
        return 950 <= ms <= 1050

print(Reading.ok(950), Reading().ok(949))
```

<a id="api-str"></a>

`str()`

返回空字符串 `""`。

`str(obj)`

返回对象的字符串表示。`str(42)` 为 `"42"`。

`str(data, encoding)`

根据编码把字节串解释为文本。`str(b"AB", "utf-8")` 得到 `"AB"`。省略编码时，`str(b"AB")` 得到包含字面量前缀和引号的表示。

<a id="api-sum"></a>

`sum(iterable[, start])`

从 `start` 开始，自左向右对 `iterable` 的各项求和并返回总和。`start` 默认为 0。若输入为空，返回 `start`。

计算余额可用 `sum([3, -2, 4], 10)`，结果为 15。处理大量生成的数据时，`sum(x*x for x in values)` 可以边生成边累加。拼接字符串序列可使用 `str.join`。

`start` 只能按位置传入。`sum([], 5)` 返回 5，`sum([], start=5)` 引发 `TypeError`。将起始值设为 `0.0` 可从第一项开始作浮点加法。

<a id="api-super"></a>

`super()`

在方法中取得沿继承关系继续查找属性的代理。

若子类在基类计算的基础上增加步骤，可通过 `super()` 查找基类方法，由它操作当前实例。若在重写的方法内改用 `self.value()`，则会递归调用重写后的方法。

```python
class Base:
    def value(self):
        return 3

class Adjusted(Base):
    def value(self):
        return super().value() + 2

print(Adjusted().value())  # 5
```

<a id="api-tuple"></a>

`tuple([iterable])`

依迭代次序返回不可变元组。

空调用返回 `()`。将坐标列表转成元组可以固定外层序列。各分量都可哈希时，所得元组可作为字典键。只有一个元素的元组显示式需要逗号，如 `(4,)`。

若输入已经是元组，无需依靠构造函数来建立新标识。拼接和切片对外层序列起作用，其中所引用的可变对象仍可共享。

<a id="api-type"></a>

`type(obj)`

返回 obj 的运行时类型。需要接受子类时使用 `isinstance`。

例如 `type(7) is int` 为真，`type(7 / 1) is float` 也为真。仅看显示的数值，有时难以区分大小相同的整数和浮点结果。

`type(name, bases, namespace)`

用字符串 `name`、基类元组 `bases` 和属性字典 `namespace` 创建类。常规的 [class 语句](python-07-flow.zh_CN.md#section-5)在执行类体时构造这个字典。例中的 `Point` 与它的实例分别作为 `type` 的单个实参。

```python
Point = type("Point", (), {"x": 0})
p = Point()
print(type(p) is Point)   # True
print(type(Point) is type)  # True
print(p.x)                 # 0
```

<a id="api-zip"></a>

`zip(*iterables)`

在多个可迭代对象上并行迭代，返回一个元组迭代器。第 `i` 个元组包含每个输入的第 `i` 项。最短的输入耗尽时，迭代结束。

```pycon
>>> list(zip(range(3), ['fee', 'fi', 'fo', 'fum']))
[(0, 'fee'), (1, 'fi'), (2, 'fo')]
```

长度不同不会引发异常。若每个读数都必须有配对项，配对坐标前先检查两个序列的长度。只有一个输入时，每次结果为单元素元组。

```python
print(list(zip([1, 2, 3], ["a", "b"])))
print(list(zip([1, 2])))
```

结果依次是 `[(1, 'a'), (2, 'b')]` 和 `[(1,), (2,)]`。

用星号把一组等长的行展开为实参，可以按列读取。`rows = [(1, 2), (3, 4)]` 时，`list(zip(*rows))` 得到 `[(1, 3), (2, 4)]`。任一行为空时没有完整列，结果也为空。无参数的 `zip()` 直接产生一个空迭代器。

<a id="api-__import__"></a>

`__import__(name)`

按名称导入模块。动态拼接的名称不参与编辑器的静态依赖收集。

传入简单模块名时返回模块对象。例如 `m = __import__("math")` 将结果绑定到 `m`。查找失败时引发 `ImportError`。显式写出 `import math as m`，编辑器就能从源码中识别这项依赖。

**可用性**　内置命名空间不含 `enumerate`、`filter` 或 `reversed`。以下写法按逆序取得下标和对应元素。

```python
a = [12, 18, 30]
for i in range(len(a) - 1, -1, -1):
    print(i, a[i])
```
