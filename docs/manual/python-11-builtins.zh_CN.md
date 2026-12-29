# 内置函数

[CASIO Python](python.zh_CN.md) » [库参考](python-library.zh_CN.md) » 内置函数  |  [上一页](python-library.zh_CN.md)  |  [下一页](python-12-methods.zh_CN.md)

解释器在内置命名空间中提供以下函数和类型。按字母顺序排列。方括号括起可以省略的实参。可变长度的实参列表用星号表示。容器的方法另见[内置类型](python-12-methods.zh_CN.md)。

## A 至 F

`abs(x)`

返回数的绝对值。复数的结果为模。

`all(iterable)`

每项均为真时返回 `True`。遇到假值即停止。空迭代对象返回 `True`。

`any(iterable)`

遇到第一个真值时返回 `True`。空迭代对象返回 `False`。

`bin(n)`

返回以 `0b` 开头的二进制整数字符串。负号位于前缀之前。

`bool([x])`

按条件测试规则转换为布尔值。省略参数得到 `False`。

`bytes()`

`bytes(source)`

从字节值序列构造不可变字节串。整数参数指定零字节的数量。

`bytes(text, encoding)`

把文本转换成字节串。例如 `bytes("AB", "utf-8")` 得到 `b"AB"`。在本机的字符串类型上没有 `encode` 方法。详见[字节与整数](python-12-methods.zh_CN.md#section-7)。

`callable(obj)`

返回对象是否支持调用。参数是否匹配在调用时检查。

`chr(i)`

返回编码为 i 的单字符字符串。`chr(65)` 为 `"A"`。

`classmethod(function)`

将函数包装为类方法。第一个隐式实参是类。

`complex()`

`complex(real[, imag])`

由实部和虚部构造复数。省略的虚部为零。

`dict([source])`

从映射或键值对序列建立字典。键重复时保留最后一个值。

`dir([obj])`

列出当前命名空间或给定对象提供的名称。`dir(math)` 可查看模块成员。

`divmod(a, b)`

对整数返回 `(a // b, a % b)`。除数为零时引发 `ZeroDivisionError`。

`eval(expression)`

解析表达式字符串并返回求值结果。语句应使用 `exec`。

`exec(source)`

执行字符串中的语句，返回 `None`。代码在计算器上执行。

`float()`

`float(x)`

将数或十进制字符串转换成浮点数。`float("1e-3")` 近似等于 0.001。

## G 至 M

`getattr(obj, name[, default])`

取得字符串 name 指定的属性。属性不存在时返回给定的默认值，否则引发 `AttributeError`。

`globals()`

返回当前模块的全局命名空间字典。

`hasattr(obj, name)`

测试 obj 是否具有指定名称的属性。

`hash(obj)`

返回对象的哈希值。列表等不可哈希对象引发 `TypeError`。

`hex(n)`

返回带 `0x` 前缀的十六进制整数字符串。

`id(obj)`

返回对象的标识整数。只在对象存活期间保证唯一。

`input([prompt])`

先输出可选提示符，再读一行，返回去掉行尾换行符的字符串。要读整数可用 `int(input())`。

在 fx-9860GIII 3.50 的提示框中，长度不超过 16 个字符的提示能完整显示。更长的提示只保留前 15 个字符并加上 `~`。用简短提示注明单位，把更长的说明放到前一条 `print` 中。

`int()`

`int(x[, base])`

浮点数向零截断。字符串按指定进制解析，默认为十进制。`int("1f", 16)` 返回 31。无效数字引发 `ValueError`。

省略参数时返回 0。`base=0` 表示根据字符串前缀选择进制。下例中的进制按位置传入。

```python
print(int("0b1011", 0))   # 11
print(int("ff", 16))      # 255
print(int(-2.9))          # -2
```

`isinstance(obj, classinfo)`

当 obj 为给定类或其子类的实例时返回 `True`。

`issubclass(cls, classinfo)`

判断 cls 是否为给定类或其子类。

`iter(iterable)`

取得迭代器。对迭代器本身调用不使其回到起点。

`len(obj)`

返回容器中的项数。生成器没有预先确定的长度。

`list([iterable])`

按迭代顺序创建新列表。对列表调用产生浅副本。

`locals()`

返回当前局部命名空间。不要依靠修改结果来重绑定函数局部变量。

`map(function, iterable, *others)`

按次取出各输入的下一项调用 function，返回产生这些结果的迭代器。

`max(iterable)`

`max(a, b, *others)`

返回最大项。单独传入空序列时引发 `ValueError`。

`max(iterable, *, key, default)`

`key` 和 `default` 均为可选关键字实参。`key` 对每个元素产生用于比较的值，返回的仍是原元素。`default` 指定空输入的返回值。多个位置实参表示多个候选项时，可用 `key` 选择比较规则。

```python
print(max([-8, 2, 5], key=abs))  # -8
print(max([], default=0))        # 0
```

`min(iterable)`

`min(iterable, *, key, default)`

`min(a, b, *others)`

返回最小项。比较规则与 `max` 相同。

## N 至 R

`next(iterator)`

返回下一项。耗尽时引发 `StopIteration`。此实现不接受第二个默认值参数。

`object()`

创建基类 object 的一个新实例。

`oct(n)`

返回带 `0o` 前缀的八进制整数字符串。

`open(name)`

该名称存在于内置命名空间。在所列系统上，尝试打开不存在的文本文件得到 `None`。导入同目录模块应使用 [import](python-10-modules.zh_CN.md)。

`ord(c)`

返回单字符字符串的整数编码，与 `chr` 相反。

`pow(x, y)`

返回 `x ** y`。传入第三个模数参数会引发 `NotImplementedError`。另见 [math](python-13-math.zh_CN.md) 中的浮点乘幂。

`print(*objects, sep=" ", end="\n")`

将对象转换成文本，依次输出，在相邻项之间插入 sep，最后追加 end。无对象时只写 end。

`range(stop)`

`range(start, stop[, step])`

返回整数范围。默认起点为 0，默认步长为 1。正步长时只含小于 stop 的值，负步长时只含大于 stop 的值。零步长引发 `ValueError`。

```python
print(list(range(5, 0, -2)))  # [5, 3, 1]
print(list(range(5, 0)))      # []
```

`repr(obj)`

返回对象的可打印表示。字符串的表示保留定界引号和转义。

`round(number[, ndigits])`

舍入到指定的小数位。省略 ndigits 时返回最接近的整数。浮点近似会影响舍入结果。

## S 至 Z

`set([iterable])`

构造只含互不相等的可哈希元素的集合。

`setattr(obj, name, value)`

设置字符串 name 指定的属性。相当于对相应属性赋值。

**slice**

切片下标的内置类型。OS 3.50 和 3.71 上直接调用 `slice(3)`、`slice(1, 3)` 或 `slice(1, 3, 2)` 都会引发 `TypeError`。请使用[切片语法](python-05-expressions.zh_CN.md#section-2)，例如 `items[1:3]`。

`sorted(iterable, key=None, reverse=False)`

返回包含输入项的新有序列表。key 指定用于比较的值，reverse 为真时按降序排列。

`staticmethod(function)`

将函数包装为静态方法，访问时不绑定实例或类。

`str()`

`str(obj)`

返回对象的字符串表示。`str(42)` 为 `"42"`。

`str(data, encoding)`

根据编码把字节串解释为文本。`str(b"AB", "utf-8")` 得到 `"AB"`。省略编码时，`str(b"AB")` 得到包含字面量前缀和引号的表示。

`sum(iterable[, start])`

从 start 依次加上输入项。省略 start 时从 0 开始。空输入返回起始值。

`super()`

在方法中取得沿继承关系继续查找属性的代理。

`tuple([iterable])`

依迭代次序返回不可变元组。

若输入已经是元组，无需依靠构造函数来建立新标识。拼接和切片对外层序列起作用，其中所引用的可变对象仍可共享。

`type(obj)`

返回 obj 的运行时类型。需要接受子类时使用 `isinstance`。

`zip(*iterables)`

返回逐项配对的迭代器。每个结果是一个元组，最短输入耗尽时停止。

`__import__(name)`

按名称导入模块。动态拼接的名称不参与编辑器的静态依赖收集。

**可用性**　内置命名空间不含 `enumerate`、`filter` 或 `reversed`。以下写法按逆序取得下标和对应元素。

```python
a = [12, 18, 30]
for i in range(len(a) - 1, -1, -1):
    print(i, a[i])
```
