# 8. 输入与输出

到目前为止我们已遇到过两种写入值的方式: 表达式语句和 [`print()`](python-11-builtins.zh_CN.md#api-print) 函数。在计算器上，表达式的值在 SHELL 中回显。脚本用 `print()` 输出结果。

<a id="section-1"></a>

## 8.1. str 和 repr

如果不需要花哨的输出，只想快速显示变量进行调试，可以用 [`repr()`](python-11-builtins.zh_CN.md#api-repr) 或 [`str()`](python-11-builtins.zh_CN.md#api-str) 函数把值转化为字符串。

`str()` 函数返回供人阅读的值，`repr()` 则生成适于解释器读取的值。对于没有支持供人阅读展示结果的对象， `str()` 返回与 `repr()` 相同的值。 一般情况下，数字、列表或字典等结构的值，使用这两个函数输出的表现形式是一样的。 字符串有两种不同的表现形式。

```pycon
>>> s = 'Hello, world.'
>>> str(s)
'Hello, world.'
>>> repr(s)
"'Hello, world.'"
>>> str(1/7) == repr(1/7)
True
>>> x = 10 * 3.25
>>> y = 200 * 200
>>> s = 'The value of x is ' + repr(x) + ', and y is ' + repr(y) + '...'
>>> print(s)
The value of x is 32.5, and y is 40000...
>>> hello = 'hello, world\n'
>>> hellos = repr(hello)
>>> print(hellos)
'hello, world\n'
>>> repr((x, y, ('spam', 'eggs')))
"(32.5, 40000, ('spam', 'eggs'))"
```

<a id="section-2"></a>

## 8.2. 字符串的 format() 方法

[`str.format()`](python-12-methods.zh_CN.md#api-str.format) 方法的基本用法如下所示：

```pycon
>>> print('We are the {} who say "{}!"'.format('knights', 'Ni'))
We are the knights who say "Ni!"
```

花括号及之内的字符（称为格式字段）被替换为传递给 [`str.format()`](python-12-methods.zh_CN.md#api-str.format) 方法的对象。花括号中的数字表示传递给 `str.format()` 方法的对象所在的位置。

```pycon
>>> print('{0} and {1}'.format('spam', 'eggs'))
spam and eggs
>>> print('{1} and {0}'.format('spam', 'eggs'))
eggs and spam
```

[`str.format()`](python-12-methods.zh_CN.md#api-str.format) 方法中使用关键字参数名引用值。

```python
print('This {food} is {adjective}.'.format(
      food='spam', adjective='absolutely horrible'))
```

```text
This spam is absolutely horrible.
```

位置参数和关键字参数可以任意组合：

```python
print('The story of {0}, {1}, and {other}.'.format('Bill', 'Manfred',
                                                   other='Georg'))
```

```text
The story of Bill, Manfred, and Georg.
```

在 `':'` 后传递整数，为该字段设置最小字符宽度，常用于列对齐：

举个例子，以下几行代码将产生一组整齐的数据列，包含给定的整数及其平方与立方：

```python
for x in range(1, 11):
    print('{0:2d} {1:3d} {2:4d}'.format(x, x*x, x*x*x))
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

`d` 表示以十进制整数形式输出。有关对齐、填充和精度，参阅[替换字段与格式说明](python-12-methods.zh_CN.md#section-8)。

<a id="section-3"></a>

## 8.3. 从键盘读取数据

[`input`](python-11-builtins.zh_CN.md#api-input) 显示提示，读入以 [[key:EXE]] 提交的一行，返回去掉行结束符的字符串。站号 `025` 的前导零是标识符的一部分，保留为字符串即可。要用高度做算术运算，先将其转换为整数。

```python
station = input("Station? ")
height = int(input("Height mm? "))
print(station, "{:.3f} m".format(height / 1000))
```

同一行可以输入多个字段。`split(",")` 按逗号分割字符串。以下代码要求输入恰好两个整数，例如 `14,28`。字段数不符或整数转换失败都会引发 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。

```python
x, y = input("x,y? ").split(",")
print(int(x) + int(y))
```

<a id="section-4"></a>

## 8.4. 从模块读取数据

计算器中的 [`open`](python-11-builtins.zh_CN.md#api-open) 不提供桌面 Python 的普通文件流接口。对于多次运行都要使用的一组固定数据，可以将它单独保存为 Python 模块。例如，将下列定义保存为 `levels.py`。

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
