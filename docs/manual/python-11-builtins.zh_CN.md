# 内置函数

解释器在内置命名空间中提供以下函数和类型。按字母顺序排列。签名中的方括号标出可省略的实参。`*args` 接收任意个位置实参，`**kwargs` 接收关键字实参。单独的 `*` 标明其后的形参只接受关键字实参。`=...` 表示该形参可以省略，省略时的行为见条目正文。容器的方法另见[内置类型](python-12-methods.zh_CN.md)。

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

返回数的绝对值。复数的结果为模。

整数参数得到整数，浮点参数得到浮点数。若 `z = 3 + 4j`，则 `abs(z)` 为 `5.0`，即该点到复平面原点的距离。判断有符号的测量误差是否在容差内时，用 `abs(observed - expected)` 可以同时考虑正负两个方向。

<a id="api-all"></a>

`all(iterable)`

每项均为真时返回 `True`。遇到假值即停止。空迭代对象返回 `True`。

空输入中找不到反例，因此返回真。若序列必须至少有一个读数，判断条件可写成 `bool(data) and all(x > 0 for x in data)`。生成器对象即使已耗尽，其本身的真值仍可为真。

<a id="api-any"></a>

`any(iterable)`

遇到第一个真值时返回 `True`。空迭代对象返回 `False`。

`all` 和 `any` 都会把迭代器推进到足以确定结果的那一项之后。若后续某一项求值时会引发异常，提前确定结果就能跳过该项。

```python
it = iter([0, 0, 4, 9])
print(any(it), next(it))  # True 9
print(all([]), any([]))   # True False
```

<a id="api-bin"></a>

`bin(n)`

返回以 `0b` 开头的二进制整数字符串。负号位于前缀之前。

`bin(-5)` 为 `"-0b101"`。要查看有符号数的低八位，先用掩码截取。`bin(-5 & 255)` 为 `"0b11111011"`。转换时不会在正数前自动补零到固定宽度。

<a id="api-bool"></a>

`bool([x])`

按条件测试规则转换为布尔值。省略参数得到 `False`。

`"0"` 和 `"False"` 都是非空字符串，转换结果均为 `True`。从键盘读入数值标志时，先把文本转换为整数再判断，或直接将文本与 `"1"` 比较。

<a id="api-bytes"></a>

`bytes()`

返回空字节串 `b""`。`len(bytes())` 为零。

`bytes(source)`

从字节值序列构造不可变字节串。整数参数指定零字节的数量。

字节值超出范围时引发 `ValueError`。要将高、低两个字节合并成整数，将生成的字节串传给 [int.from_bytes](python-12-methods.zh_CN.md#api-int.from_bytes)。

空调用得到 `b""`。`bytes(3)` 的长度为 3，内容为三个零字节。`bytes([3])` 的长度为 1，存入的是数值 3。单个字节的无符号数值范围是 0 至 255。

`bytes(text, encoding)`

把文本转换成字节串。例如 `bytes("AB", "utf-8")` 得到 `b"AB"`。在本机的字符串类型上没有 `encode` 方法。详见[字节与整数](python-12-methods.zh_CN.md#section-7)。

<a id="api-callable"></a>

`callable(obj)`

返回对象是否支持调用。参数是否匹配在调用时检查。

`callable(int)` 为真，`callable(3)` 为假。`items.append` 这样的绑定方法可调用。写为 `items.append(x)` 就会立即修改列表，并产生不可调用的结果 `None`。

<a id="api-chr"></a>

`chr(i)`

返回编码为 i 的单字符字符串。`chr(65)` 为 `"A"`。

在运行 OS 3.50 的 fx-9860GIII 上，编码范围是 0 至 255。`ord(chr(255))` 返回 255，`chr(256)` 引发 `ValueError`。其中可打印的 ASCII 字符范围为 32 至 126。

生成数字字符时，对 `0 <= d <= 9` 使用 `chr(ord("0") + d)`。字符编码与字形表示的数字不同。例如 `ord("7")` 是 55，`int("7")` 则是 7。

<a id="api-classmethod"></a>

`classmethod(function)`

将函数包装为类方法。第一个隐式实参是类。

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

空调用得到复数零。实数参数构造的 `complex(3, -4)` 等于 `3 - 4j`。复数可以做算术运算和相等比较，使用 `<` 或 `>` 排序会引发 `TypeError`。若要按模排序，用 `abs` 取得比较值。

<a id="api-dict"></a>

`dict([source], **kwargs)`

也可用关键字指定条目。关键字的名称作为字符串键，按位置传入的条目先写入。`dict([("x", 1)], x=2, y=3)` 包含 `"x"` 和 `"y"`，分别对应 2 和 3。

从映射或键值对序列建立字典。键重复时保留最后一个值。

新映射拥有独立的条目。键必须可哈希，值按引用保存。`dict([("x", 1), ("x", 4)])` 的结果只含一个键，对应值为 4。省略来源相当于空字典显示式 `{}`。

<a id="api-dir"></a>

`dir([obj])`

列出当前命名空间或给定对象提供的名称。`dir(math)` 可查看模块成员。

结果是字符串列表。用 `"sqrt" in dir(math)` 判断列表中是否有某个成员名。列出函数名不代表该函数接受任意调用形式。已知属性名时，可用 `getattr` 取值。

<a id="api-divmod"></a>

`divmod(a, b)`

对整数返回 `(a // b, a % b)`。除数为零时引发 `ZeroDivisionError`。

执行 `q, r = divmod(a, b)` 后，满足 `a == b*q + r`。当 `b > 0` 时，余数非负且小于 `b`。例如 `divmod(-1, 60)` 得到 `(-1, 59)`，表示零点前一秒位于前一分钟的第 59 秒。

实数参数可以包含浮点数。`divmod(3.5, 1.5)` 的商为 2，余数为 0.5。复数参数引发 `TypeError`。

<a id="api-eval"></a>

`eval(expression[, globals[, locals]])`

解析表达式字符串并返回求值结果。语句应使用 `exec`。

输入按 Python 源码处理，算术、名称查找和函数调用均按通常规则执行。`eval("2 + 3")` 返回 5。`"x = 3"` 是赋值语句，在这里引发 `SyntaxError`。读取数值时，`int` 和 `float` 可解析数字文本，不会执行任意表达式。

给出 `globals` 时，用该字典解析全局名称。省略 `locals` 时，局部查找也在同一字典中进行。若两个字典都给出，先查 `locals`。例如 `eval("v+1", {"v": 4}, {"v": 7})` 返回 8。参数的作用域只对这次求值有效。参见[表达式输入](python-toplevel.zh_CN.md#section-4)。

<a id="api-exec"></a>

`exec(source[, globals[, locals]])`

执行字符串中的语句，返回 `None`。代码在计算器上执行。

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

空调用得到 `0.0`。`"12 cm"` 等不合数值格式的字符串会引发 `ValueError`。浮点数的精度有限，大整数转换成浮点数再转回整数时可能丢失低位。计数时使用整数，到需要除法时再求比值。

fx-9860GIII OS 3.50 还接受 `"inf"`、`"-inf"` 和 `"nan"`。溢出浮点表示范围的十进制输入如 `"1e400"` 可产生正无穷。若所需的是给定范围内的实数，转换成功之后仍可直接使用 `lo <= x <= hi`。两个界限有限时，这条判断也会排除无穷和 NaN。

<a id="section-2"></a>

## G 至 M

<a id="api-getattr"></a>

`getattr(obj, name[, default])`

取得字符串 name 指定的属性。属性不存在时返回给定的默认值，否则引发 `AttributeError`。

默认值只处理查找失败。例如 `f = getattr(math, "sqrt", None)` 查到属性后得到函数，随后调用 `f(-1)` 仍会引发 `ValueError`。若需区分属性缺失和属性值为 `None`，可用单独创建的 `object()` 作默认值。

<a id="api-globals"></a>

`globals()`

返回当前模块的全局命名空间字典。

该映射属于定义当前函数的模块。即使模块以别名导入，它仍有自己的全局字典。函数内的局部形参与字典中的同名条目彼此独立。

在函数中，`globals()["rate"]` 取得模块中的 `rate`，即使函数另有名为 `rate` 的形参也是如此。给尚不存在的名称建立绑定时，显式的 [global](python-04-scope.zh_CN.md#section-3) 声明使赋值目标在源程序里一目了然。

<a id="api-hasattr"></a>

`hasattr(obj, name)`

测试 obj 是否具有指定名称的属性。

属性名以字符串给出。查字典条目时使用成员检测。若 `d = {"x": 7}`，则 `"x" in d` 为真，而 `hasattr(d, "x")` 为假。

<a id="api-hash"></a>

`hash(obj)`

返回对象的哈希值。列表等不可哈希对象引发 `TypeError`。

相等的键必须给出相同的哈希值。两个不相等的键也可能给出相同的整数，因此是否指向同一条目仍由相等比较决定。用整数元组作为坐标键时可以同时保留两个分量。

<a id="api-hex"></a>

`hex(n)`

返回带 `0x` 前缀的十六进制整数字符串。

`hex(31)` 得到 `"0x1f"`。用 `int(text, 0)` 解析这段文本时，会根据前缀还原原整数。负数的负号放在前缀之前。

<a id="api-id"></a>

`id(obj)`

返回对象的标识整数。只在对象存活期间保证唯一。

同一存活对象的两个引用有相同的标识。对象消失后，其标识可被新对象复用。比较当前两个引用可直接用 `is`，保存实验记录时另设实验编号。

<a id="api-input"></a>

`input([prompt])`

先输出可选提示符，再读一行，返回去掉行尾换行符的字符串。要读整数可用 `int(input())`。

未输入字符就提交时返回 `""`。用空行结束数据输入时，在转换前先判断这个值。字符串 `"0"` 非空，输入后按 [[key:EXE]]，转换即得到一个正常的零读数。

在 fx-9860GIII 3.50 的提示框中，长度不超过 16 个字符的提示能完整显示。更长的提示只保留前 15 个字符并加上 `~`。用简短提示注明单位，把更长的说明放到前一条 `print` 中。

<a id="api-int"></a>

`int()`

返回整数 `0`。

`int(x[, base])`

浮点数向零截断。字符串按指定进制解析，默认为十进制。`int("1f", 16)` 返回 31。无效数字引发 `ValueError`。

省略参数时返回 0。进制参数为零时根据字符串前缀选择进制。进制必须按位置传入。在 OS 3.50 上，`int("ff", base=16)` 引发 `TypeError`。

```python
print(int("0b1011", 0))   # 11
print(int("ff", 16))      # 255
print(int(-2.9))          # -2
```

允许数值前后有空白以及数字前有一个正号或负号。`int("  +7  ")` 返回 7。带小数点的字符串 `"7.0"` 和带分组符的 `"1_000"` 都引发 `ValueError`。以 0 为基数时，`int("0x10", 0)` 为 16。给已经是数值的实参指定基数，如 `int(9, 2)`，会引发 `TypeError`。

<a id="api-isinstance"></a>

`isinstance(obj, classinfo)`

当 obj 为给定类或其子类的实例时返回 `True`。

用类的元组可表示多个备选类型。例如 `isinstance(3, (int, float))` 为真。计算接受整数和浮点数两种表示时，可用这一判断检查输入。数字字符串仍需单独转换。

<a id="api-issubclass"></a>

`issubclass(cls, classinfo)`

判断 cls 是否为给定类或其子类。

第一个参数传类本身。`issubclass(IndexError, LookupError)` 为真。根据相同的继承关系，`except LookupError` 可以处理超出范围的列表下标。

<a id="api-iter"></a>

`iter(iterable)`

取得迭代器。对迭代器本身调用不使其回到起点。

对同一个列表分别调用会得到相互独立的迭代器。对生成器调用则共享生成器当前的位置。只取一项用 `next`，收集全部剩余项可把迭代器传给 `list`。

调用形式 `iter(callable, sentinel)` 在本机引发 `TypeError`。需读到某个终止值为止时，用循环逐次调用，遇到该值时执行 `break`。

<a id="api-len"></a>

`len(obj)`

返回容器中的项数。生成器没有预先确定的长度。

对生成器调用 `len` 会引发 `TypeError`。用 `sum(1 for x in it)` 统计迭代器剩余项数会消耗这些项。对字典取长度得到不同键的个数，对二维列表则得到行数。

<a id="api-list"></a>

`list([iterable])`

按迭代顺序创建新列表。对列表调用产生浅副本。

无参数时返回空列表。`list("AB")` 得到 `["A", "B"]`，`list(b"AB")` 得到 `[65, 66]`。输入为生成器时，构造过程会将其消耗至结束，并保存每个结果。

<a id="api-locals"></a>

`locals()`

返回解释器当前用于局部名称查找的字典。修改这个字典不会给普通函数的局部变量重新赋值。

在模块顶层，`locals() is globals()` 为真。在类体中，字典包含迄今已执行的类属性定义。在 fx-9860GIII OS 3.50 的普通模块级函数内，`locals()` 返回模块字典，函数的形参和局部变量并不会作为条目出现。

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

按次取出各输入的下一项调用 function，返回产生这些结果的迭代器。

函数每次从各个输入接收一项，最短输入耗尽后停止。转换错误会在请求相应结果时发生，因此需要处理转换失败时，应保护迭代过程。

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

空输入的默认值直接返回，不传给 `key`。例如 `max([], key=abs, default=-3)` 为 −3。在 OS 3.50 上，`max([1, 2], key=None)` 会尝试调用 `None` 并引发 `TypeError`。按元素本身比较时，省略 `key`。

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

返回下一项。耗尽时引发 `StopIteration`。此实现不接受第二个默认值参数。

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

创建基类 object 的一个新实例。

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

例如 `oct(64)` 得到 `"0o100"`。前缀中的第一个字符是数字零，后一个是字母 o。无前缀的八进制数字可用 `int("100", 8)` 读取。

<a id="api-open"></a>

`open(name[, mode])`

在计算器上，`open("missing.txt")` 返回 `None`，没有可供读写的流对象。直接在该结果上调用 `read` 或 `write` 会引发 `AttributeError`。使用 [import](python-10-modules.zh_CN.md) 加载同目录的源模块。对于固定数据集，可在该模块中给列表或元组命名，导入后按名称取值。

在 fx-9860GIII OS 3.50 上，即使 `A.py` 是当前正在执行的文件，`open("A.py")` 和 `open("A.py", "r")` 也都返回 `None`。因此不能用这个函数判断文件是否存在，`with open(...) as f:` 也得不到上下文管理器。键盘输入用 [input](python-11-builtins.zh_CN.md#api-input)，固定数据的组织方法见[从文件取得一组数据](python-tio.zh_CN.md#section-4)。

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

将对象转换成文本，依次输出，在相邻项之间插入 sep，最后追加 end。无对象时只写 end。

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

返回对象的可打印表示。字符串的表示保留定界引号和转义。

`print(repr("a\nb"))` 在一行内显示转义序列，`print("a\nb")` 则在两个字母之间输出换行符。比较输入时，用 `repr` 可以发现意外的制表符、换行符和空格。

<a id="api-round"></a>

`round(number[, ndigits])`

舍入到指定的小数位。省略 ndigits 时返回最接近的整数。浮点近似会影响舍入结果。

在 OS 3.50 上，输入为整数时即使 `ndigits` 为负也保持原值。例如 `round(25, -1)` 得到 25，而 `round(25.0, -1)` 得到 20.0。若非负计数在中点需要向上取整，用整数表达式 `(n + 5) // 10 * 10` 即可按此规则取最接近的整十数。

当值恰好在两个整数的中点时，取其中的偶数。因此 `round(2.5)` 为 2，`round(3.5)` 为 4。若标签要求显示两位小数，可用 `"{:.2f}".format(x)`。指定舍入位数不会固定输出时末尾零的个数。

舍入数值和格式化文本在中点的结果可以不同。fx-9860GIII OS 3.50 上 `round(1.25, 1)` 得到浮点数 `1.2`，`"{:.1f}".format(1.25)` 则得到文本 `"1.3"`。`round(-2.5)` 为 −2，`"{:.0f}".format(-2.5)` 为 `"-3"`。当显示和后续计算必须使用同一个值时，先求出所需的数值，再将这个结果格式化。

<a id="section-4"></a>

## S 至 Z

<a id="api-set"></a>

`set([iterable])`

构造只含互不相等的可哈希元素的集合。

空调用返回空集合。空花括号 `{}` 表示字典。按升序列出不重复的整数读数可用 `sorted(set(values))`。把列表作为集合元素会引发 `TypeError`。

<a id="api-setattr"></a>

`setattr(obj, name, value)`

设置字符串 name 指定的属性。相当于对相应属性赋值。

该操作返回 `None`。属性可写时，`setattr(point, "x", 4)` 的效果与 `point.x = 4` 相同。要修改键为字符串 `"x"` 的字典条目，应使用 `d["x"] = 4`。

<a id="api-slice"></a>

`slice`

切片下标的内置类型。OS 3.50 和 3.71 上直接调用 `slice(3)`、`slice(1, 3)` 或 `slice(1, 3, 2)` 都会引发 `TypeError`。请使用[切片语法](python-05-expressions.zh_CN.md#section-2)，例如 `items[1:3]`。

<a id="api-sorted"></a>

`sorted(iterable, *, key=None, reverse=False)`

返回包含输入项的新有序列表。key 指定用于比较的值，reverse 为真时按降序排列。

`key` 和 `reverse` 必须按关键字传入。传入第二个位置实参，如 `sorted([2, 1], None)`，会引发 `TypeError`。将两个整数降序排列可写成 `sorted([1, 2], reverse=True)`。

来源可以是任意可迭代对象。传入列表时原顺序保留，传入迭代器时则会消耗它。若两字段记录按第二项排序、相同时按第一项排序，可传入 `key=lambda row: (row[1], row[0])`。结果中保留原记录。

fx-9860GIII OS 3.50 的排序不稳定。比较键相等的项可能交换位置。例如 `sorted([2, -2], key=abs)` 的结果是 `[-2, 2]`。若需要让同一组内的记录保持原次序，可以在比较键后附加一个递增的下标。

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

从 start 依次加上输入项。省略 start 时从 0 开始。空输入返回起始值。

计算余额可用 `sum([3, -2, 4], 10)`，结果为 15。处理大量生成的数据时，`sum(x*x for x in values)` 可以边生成边累加。拼接字符串序列可使用 `str.join`。

`start` 作为第二个位置实参给出。fx-9860GIII OS 3.50 对 `sum([], 5)` 直接返回 5，对 `sum([], start=5)` 引发 `TypeError`。若要从一组整数一开始就作浮点累加，可以指定起始值 `0.0`。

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

返回逐项配对的迭代器。每个结果是一个元组，最短输入耗尽时停止。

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
