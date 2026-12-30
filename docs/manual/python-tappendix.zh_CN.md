# 16. 附录

<a id="section-1"></a>

## 16.1. 交互模式

计算器的交互式解释器在 SHELL 中运行。按 [[key:F4]] (SHELL) 进入后，用 [[key:UP]] 和 [[key:DOWN]] 从历史记录中选择一行，按 [[key:EXE]] 复制到输入行。此时可以修改内容，或直接按 [[key:EXE]] 执行。

历史记录保留的是文本。调回表达式并重新执行时，名称按当前绑定求值。

```pycon
>>> price = 100
>>> price * 5 // 100
5
>>> price = 180
>>> price * 5 // 100
9
```

再次调回 `price * 5 // 100` 得到 `9`。如果调回的是先前的输出 `5`，执行的表达式只有常量 `5`。有关历史记录的长度、退出和再次进入 SHELL 的影响，参阅[交互式 SHELL](python-shell.zh_CN.md)。

<a id="section-2"></a>

## 16.2. 错误处理

当发生错误时，解释器会打印错误消息和栈回溯。 在交互模式下，将返回到主提示符。从文件执行程序时，未处理的异常会终止脚本。

执行命令时按 [[key:AC/ON]] 引发 [`KeyboardInterrupt`](python-12-types-exceptions.zh_CN.md#api-KeyboardInterrupt) 异常，可以由 [`try`](python-09-errors.zh_CN.md#section-2) 语句处理。下面的程序在两次读取之间被中断时，会显示已读入的整数个数。

```python
values = []
try:
    while True:
        values.append(int(input("n? ")))
except KeyboardInterrupt:
    print(len(values))
```

`except KeyboardInterrupt` 只处理用户中断。输入无法转换为整数的文本仍会触发 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。要允许重新输入，参阅[异常的处理](python-terrors.zh_CN.md#section-2)。

<a id="section-3"></a>

## 16.3. 编码风格

现在你即将编写更长、更复杂的 Python 代码段，是时候讨论一下*代码风格*了。 大多数语言都能被书写为（或更准确地说，是*被格式化*为）不同的风格；有些风格相比其他风格可读性更好。 能让别人轻松阅读你的代码总是一个好主意，而采用一种良好的代码风格对此会很有帮助。

Python 项目大多都遵循 PEP 8 的风格指南；它推行的编码风格易于阅读、赏心悦目。Python 开发者均应抽时间悉心研读；以下是该提案中的核心要点：

- 缩进，用 4 个空格，不要用制表符。
- 换行，一行不超过 79 个字符。
- 用空行分隔函数和类，及函数内较大的代码块。
- 最好把注释放到单独一行。
- 使用文档字符串。
- 运算符前后、逗号后要用空格，但不要直接在括号内使用： `a = f(1, 2) + g(3, 4)`。
- 类和函数的命名要一致；按惯例，命名类用 `UpperCamelCase`，命名函数与方法用 `lowercase_with_underscores`。命名方法中第一个参数总是用 `self`。

在计算器上，编码风格还影响程序能否在两种编辑器之间交换。源文件使用 ASCII 字符，可以用圆括号将较长的表达式分到多行。这样各行缩进后仍能在小屏幕上看清运算的层次。

```python
def distance(x1, y1, x2, y2):
    """Return the distance between two points."""
    return ((x2 - x1)**2
            + (y2 - y1)**2)**0.5

print(distance(1, 2, 4, 6))
```
