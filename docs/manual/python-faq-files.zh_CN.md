# 文件和运行问题

<a id="section-1"></a>

## 为什么能在存储管理中看到文件，PYTHON 列表却没有？

先查看当前目录和实际扩展名。`demo.py.txt` 属于文本文件。文件名含非 ASCII 字符时，机内列表可能忽略它。将文件另存为 `demo.py`，在存储闪存中打开同一目录。避免使用数字开头的名称和关键字。

文件列表中的名字和 `import` 中使用的名字还有一处区别。`year-2.py` 虽然可以作文件名，连字符在 Python 源码中是减号，`import year-2` 是语法错误。将文件命名为 `year_2.py`，在同目录的脚本中写 `import year_2` 即可。

<a id="section-2"></a>

## 为什么 RUN 能运行，OPEN 却显示 Invalid Data Size？

OPEN 要把文件装入有固定行数和行宽限制的机内编辑器。RUN 可以直接交给解释器。需要在机内修改时，可将独立计算部分拆成同目录模块，过长的表达式则用括号分成多行。见[文件格式](python-transfer.zh_CN.md#section-1)。

机内编辑器中，一行最多 127 个字符，一个文件最多 150 行。把表达式分成三个物理行，解释器仍读到一个逻辑行，编辑器则要占用三行。下面的两段相邻字符串由解释器拼接，换行和缩进不会成为字符串的内容。

```python
title = ("No.  Temp.  "
         "Pressure")
print(title)
```

<a id="section-3"></a>

## 为什么在电脑上能运行，发送到计算器后缩进出错？

检查是否混用了制表符和空格。机内编辑器打开文件时会把一个制表符展开为两个空格。把源码转换为纯空格，再检查每个 `else` 和 `except` 是否与对应的语句头对齐。

缩进层级错误也可能得到一段语法有效、输出却不同的程序。对照下例最后两行。累加属于循环体，输出总数则应在循环之外。

```python
total = 0
for n in [2, 3, 5]:
    total += n
print(total)
```

末行与 `for` 对齐，因而只显示总数 10。若多缩进一层，每加一项就显示一次当前和，输出依次为 2、5、10。两种写法中 `total` 的最终值相同。

<a id="section-4"></a>

## 为什么修改过的模块仍返回旧值？

检查修改的是本地文件还是机内副本。保存依赖后从入口重新发送项目。在同一 SHELL 内重复导入还可能得到已有的模块对象。退出 SHELL 再运行入口会重新初始化解释器。

`from arith import twice` 把函数本身绑定到当前作用域中的 `twice`。此后即使给 `arith.twice` 重新赋值，原有名称也依旧指向原函数。相反，`import arith` 之后每次调用 `arith.twice(21)` 都要在模块对象上取一次属性。详见[模块的初始化](python-10-modules.zh_CN.md#section-2)。

<a id="section-5"></a>

## 为什么有函数定义却没有输出？

定义函数不会调用它。检查文件末尾是否有实际调用，并显式打印返回值。从列表运行 `demo.py` 时模块名是 `demo`。只放在 `if __name__ == "__main__":` 分支里的调用会被跳过。

```python
def area(width, height):
    return width * height

print(__name__)
print(area(3, 4))
```

把文件保存为 `demo.py` 后从列表运行，输出依次为 `demo` 和 `12`。若最后一行只写 `area(3, 4)`，面积仍会计算，脚本随即丢弃返回值。在 SHELL 提示符处输入相同的调用则会回显返回值。

<a id="section-6"></a>

## 怎样读懂一句错误信息？

一条导入语句也会执行程序。假定 `main.py` 先执行 `import table`，而 `table.py` 中的第一张表由 `int("1.5")` 计算得来。SHELL 报告的调用经过两个文件，最后一行的异常类型是 `ValueError`。计算器已经找到了 `table.py`，问题出在把带小数的字符串当成整数读入。改变目录或文件名无济于事。

同一句 `import table` 还可能引发 `ImportError`。如果最后列出的源码位置在 `main.py` 的导入行，缺失的可能就是 `table`。如果位置在 `table.py` 中的 `import units`，程序找不到的则是 `units`。`from table import rate` 又多出一步。在模块初始化完成之后，还要从中取出 `rate`。模块中只定义了 `RATE` 也会使这一步失败。

`SyntaxError` 另有含义。解释器还在读程序时就无法继续，指出的常常是第一个无法接在前文之后的符号。前一行末尾遗漏的右括号可能使下一行的赋值看起来像函数实参。详见[语法错误](python-terrors.zh_CN.md#section-1)和[异常传播](python-09-errors.zh_CN.md#section-3)。
