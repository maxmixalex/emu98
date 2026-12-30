# 类型标注

<a id="section-1"></a>

## 函数注解

固件接受形参与返回值注解。调用函数时，解释器不强制检查这些类型。编辑器将当前缓冲区和相邻模块交给 Astral ty 分析。省略返回值注解时，分析器根据可达的返回表达式推断结果类型。

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

两个形参都是整数，因此返回值与 `value` 的推断类型均为 `int`。在**设置 → 编辑器**中开启行内类型提示即可查看。提示不占源码位置，也不会写入文件。

注解不对实参做转换。传给 `add` 的两个实参都是数字字符串时，函数体内执行的是字符串拼接。一个实参是字符串、另一个是整数时，该表达式引发 `TypeError`。在程序读入数据时完成转换，后续调用的实际类型就与声明一致。

```python
def quotient(a: int, b: int):
    if b == 0:
        return None
    return a / b

q = quotient(7, 2)
if q is not None:
    print(q + 1)
```

函数有两条正常返回路径。即使两个操作数都是整数，除法也给出浮点数。提前退出则返回 `None`。同一性判断在分支内排除了第二种结果，同时保留了商为零的有效情形。

<a id="section-2"></a>

## Literal

`typing.Literal[value, …]` 把类型限定为一组值，仅供桌面类型检查器使用。计算器没有 `typing` 模块，执行 `import typing` 会引发 `ImportError`。编辑器可以分析带有 Literal 的本地类型存根，也可直接使用内置的 `casioplot` 声明。

例如，`draw_string` 的字号参数接受 `"small"`、`"medium"` 和 `"large"`。补全该实参时只插入字符串，无需导入 typing。

```python
import casioplot as cp
cp.draw_string(1, 1, "A", (0, 0, 0), "medium")
cp.show_screen()
```

`Literal` 描述的是可接受的具体值。`"large"` 和 `"Large"` 都是 `str`，但只有前者符合这个参数的声明。若字号来自 `input`，读到的值还须在程序中分类。下例把数字键对应到三个已知名称，其他输入沿用中号。

```python
import casioplot as cp
choice = input("Size 1-3? ")
if choice == "1":
    size = "small"
elif choice == "3":
    size = "large"
else:
    size = "medium"
cp.clear_screen()
cp.draw_string(2, 2, "A", (0, 0, 0), size)
cp.show_screen()
```

字号参数在颜色之后。`(0, 0, 0)` 是单个元组实参，`size` 是第五个实参。详见 [draw_string](python-14-plot.zh_CN.md#api-casioplot.draw_string)。

<a id="section-3"></a>

## 运行时限制

OS 3.50 和 3.71 对变量注解 `count: int = 0` 引发 `SyntaxError`，可使用 `count = 0`。`from __future__ import annotations` 依赖计算器未提供的模块。发送程序时保留源文件中的导入语句。

fx-9860GIII OS 3.50 在读取函数定义时可以接受标注表达式，但不为它们求值，也不在函数对象上建立 `__annotations__`。例如 `def distance(x: float) -> float:` 中的 `float` 供阅读和分析时使用。要把字符串 `"3.5"` 转成数值，仍须在执行路径中调用 `float`。

这也解释了为什么单独声明形参类型通常不妨碍运行，而为声明另加一行 `from typing import Literal` 却会在程序开始时失败。后者是一条会执行的导入语句。要使用额外的类型名称，把声明放入存根即可。

<a id="section-4"></a>

## 模块存根

设 `scale.py` 中的函数把一项读数乘以系数。机内可执行文件可以只包含实现。

```python
def convert(reading, factor):
    return reading * factor
```

在电脑同一目录建立 `scale.pyi`，只写用于分析的签名。下面是声明文件的内容，不要用它覆盖 `scale.py`。

```text
def convert(reading: float, factor: float) -> float: ...
```

当声明和实际返回值不同，补全和悬停可能沿用已经过时的声明。修改参数或返回约定时更新两个文件。在计算器端缺少 `scale.py` 时，只有存根无法满足 `import scale`。

重载声明描述不同的调用形式。假设另有一个函数 `convert_all`，既接受一个读数，也接受读数列表。在 `scale.pyi` 中保留原声明，再加入下列声明。

```text
from typing import overload

@overload
def convert_all(x: int) -> int: ...
@overload
def convert_all(x: list[int]) -> list[int]: ...
```

计算器只需一个实现，由它在运行时选择操作。在 `scale.py` 加入下面的函数。输入列表时返回一个新列表。单独修改声明不会改变这个行为。

```python
def convert_all(x):
    if isinstance(x, list):
        return [2 * item for item in x]
    return 2 * x
```

两个重载分别说明输入和输出的对应关系。把它们合写成“接收整数或列表，返回整数或列表”，就丢失了单个整数一定得到单个整数这一信息。编辑器可根据实参选择重载，运行时则由实现中的 `isinstance` 选择实际分支。
