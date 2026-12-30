# 8. 输入与输出

在交互模式下，解释器显示表达式的值。程序则常用 `print` 输出若干项，并指定分隔符和行结束符。需要控制每项的宽度、对齐方式或小数位数时，可以先用 `str.format` 构造字符串。

<a id="section-1"></a>

## 8.1. str 和 repr

`str()` 返回供人阅读的字符串，`repr()` 返回对象的表示形式。对于许多数值对象，两者的结果相同。对字符串调用 `str` 得到字符串本身，`repr` 的结果则包含引号和必要的转义字符。

```pycon
>>> s = 'Hello, world.'
>>> print(str(s))
Hello, world.
>>> print(repr(s))
'Hello, world.'
>>> str(1/7) == repr(1/7)
True
>>> print(repr("A\nB"))
'A\nB'
```

打印列表或元组时，容器用元素各自的表示形式来显示它们。这样可以区分字符串 `"42"` 和整数 `42`，也可以看出字段两端的空格。

```pycon
>>> print("42", 42)
42 42
>>> print(["42", 42, " A "])
['42', 42, ' A ']
```

<a id="section-2"></a>

## 8.2. 格式化输出

花括号及其中的字符称为替换字段。调用 `str.format` 时，替换字段由传给该方法的对象格式化后替代。花括号内的数字指明位置实参的索引，省略编号时，按从左到右的顺序使用位置实参。

```pycon
>>> print('{0} and {1}'.format('spam', 'eggs'))
spam and eggs
>>> print('{1} and {0}'.format('spam', 'eggs'))
eggs and spam
```

在字段的冒号后指定最小宽度，常用于列对齐。下面的程序输出整数及其平方和立方。`d` 表示以十进制整数形式输出。

```python
for x in range(1, 11):
    print("{0:2d} {1:3d} {2:4d}".format(x, x*x, x*x*x))
```

```text
 1   1    1
 2   4    8
 3   9   27
 4  16   64
 5  25  125
 6  36  216
 7  49  343
 8  64  512
 9  81  729
10 100 1000
```

宽度不足时会显示完整的数。`.3f` 指定小数点后三位，`02d` 指定至少两位十进制数字并在左侧补零。字段外的双花括号 `{{` 和 `}}` 分别表示一个左花括号和一个右花括号。详见[格式说明](python-12-methods.zh_CN.md#section-8)。

```pycon
>>> import math
>>> print("{:.3f}".format(math.pi))
3.142
>>> print("{:02d}:{:02d}".format(6, 7))
06:07
```

<a id="section-3"></a>

## 8.3. 从键盘读取数据

`input` 显示提示，读入以 [[key:EXE]] 提交的一行，返回去掉行结束符的字符串。站号 `025` 的前导零是标识符的一部分，保留为字符串即可。要用高度做算术运算，先将其转换为整数。

```python
station = input("Station? ")
height = int(input("Height mm? "))
print(station, "{:.3f} m".format(height / 1000))
```

同一行可以输入多个字段。`split(",")` 按逗号分割字符串。以下代码要求输入恰好两个整数，例如 `14,28`。字段数不符或整数转换失败都会引发 `ValueError`。

```python
x, y = input("x,y? ").split(",")
print(int(x) + int(y))
```

<a id="section-4"></a>

## 8.4. 从模块读取数据

计算器中的 `open` 不提供桌面 Python 的普通文件流接口。对于多次运行都要使用的一组固定数据，可以将它单独保存为 Python 模块。例如，将下列定义保存为 `levels.py`。

```python
sites = [("025", 780), ("026", 912), ("031", 568)]
```

将调用程序与 `levels.py` 保存在同一目录。每次迭代把记录解包为站号和高度，输出的第二列以米为单位。

```python
from levels import sites

for name, height in sites:
    print(name, "{:.3f}".format(height / 1000))
```

```text
025 0.780
026 0.912
031 0.568
```

运行时修改 `sites` 只改变内存中的列表。要持久保存数据，应修改并保存模块源文件。导入模块会执行其中的顶层语句，故这种办法适用于程序自带的数据。
