# 5. 导入系统

```text
import_stmt ::= "import" module ["as" name] ("," module ["as" name])*
              | "from" module "import" ("*" | names | "(" names [","] ")")
names       ::= name ["as" name] ("," name ["as" name])*
```

<a id="section-1"></a>

## 5.1. import 与 from

一个模块内的 Python 代码通过导入操作就能够访问另一个模块内的代码。 `import` 语句是唤起导入机制的最常用方式，但不是唯一的方式。内置函数 [`__import__`](python-11-builtins.zh_CN.md#api-__import__) 也可以用来唤起导入机制。

对 [`__import__()`](python-11-builtins.zh_CN.md#api-__import__) 的直接调用将仅执行模块搜索以及在找到时的模块创建操作。不过也可能产生某些副作用，例如导入父包和更新各种缓存，只有 `import` 语句会执行名称绑定操作。

导入使用模块名，省略文件后缀 `.py`。内置模块名和源文件的主名不应重名。

| 语句 | 调用方式 |
| --- | --- |
| `import arith` | `arith.twice(3)` |
| `import arith as a` | `a.twice(3)` |
| `from arith import twice` | `twice(3)` |
| `from arith import twice as f` | `f(3)` |

基本的 import 语句（不带 `from` 子句）会分两步执行：

- 查找一个模块，如果有必要还会加载并初始化模块。

- 在当前命名空间中为 `import` 语句发生位置所处的作用域定义一个或多个名称，正如赋值语句所做的那样（包括 [`global`](python-06-statements.zh_CN.md#section-8) 和 `nonlocal` 语义）。

当语句包含多个子句（由逗号分隔）时这两个步骤将对每个子句分别执行，如同这些子句被分成独立的 import 语句一样。

如果成功获取到请求的模块，则可以通过以下三种方式之一在局部命名空间中使用它：

- 模块名后使用 `as` 时，直接把 `as` 后的名称与导入模块绑定。

- 如果没有指定其他名称，且被导入的模块为最高层级模块，则模块的名称将被绑定到局部命名空间作为对所导入模块的引用。

- 如果被导入的模块不是最高层级模块，则包含该模块的最高层级包的名称将被绑定到局部命名空间作为对该最高层级包的引用。所导入的模块必须使用其完整限定名称来访问而不能直接访问。

`from` 形式使用的过程略微繁复一些：

查找 `from` 子句中指定的模块，如有必要还会加载并初始化模块。对于 `import` 子句中指定的每个标识符：

- 检查被导入模块是否有该名称的属性。

- 如果没有，尝试导入具有该名称的子模块，然后再次检查被导入模块是否有该属性。

- 如果未找到该属性，则引发 [`ImportError`](python-12-types-exceptions.zh_CN.md#api-ImportError)。

- 否则的话，将对该值的引用存入当前命名空间，如果有 `as` 子句则使用其指定的名称，否则使用该属性的名称。

如果标识符列表改为一个星号 (`'*'`)，则在模块中定义的全部公有名称都将按 `import` 语句所在的作用域被绑定到局部命名空间。

```python
import math as m
from math import sqrt as root

print(root(9) == m.sqrt(9))  # True
root = 12
print(root, int(m.sqrt(9)))  # 12 3
```

`from m import *` 可能覆盖本模块中已有的同名定义。若两个模块都定义了 `draw`，采用 `import grid` 和 `import curve` 后，`grid.draw()` 与 `curve.draw()` 可以同时使用。

**带点号的模块名**　提供绘图扩展时，`from matplotlib import pyplot as plt` 将子模块绑定到 `plt`。表达式 `plt.plot` 访问该模块的属性。导入语句本身不在当前模块中绑定 `plot`。

导入语句也可以出现在函数体中。此时模块查找和名称绑定在调用执行到该语句时才发生。若语句是 `import math as m`，`m` 通常是函数局部名称。另一个函数不能因前一个函数执行过这条语句，就在自己的作用域中直接使用 `m`。模块对象能被多次导入共享，导入语句所建立的名称则各自遵守所在代码块的作用域规则。

<a id="section-2"></a>

## 5.2. 模块的初始化

当一个模块首次被导入时，Python 会搜索该模块，如果找到就创建一个模块对象并初始化它。如果指定名称的模块未找到，则会引发 [`ImportError`](python-12-types-exceptions.zh_CN.md#api-ImportError)。

在计算器的文件列表中运行脚本会以模块名执行脚本。例如，运行 `main.py` 时，`__name__` 为 `"main"`。执行到函数定义时创建函数，执行到调用表达式时才进入函数体。仅在 `__name__ == "__main__"` 时调用的入口在此环境中不会运行。

`from m import x` 在导入方创建绑定。此后对 `m.x` 重新赋值不会更新该绑定。循环导入可能在另一个模块完成初始化之前访问它的属性。

把输入、绘图和输出放到入口脚本里，可以控制这些操作发生的时机。公用模块顶层的一条 [`input()`](python-11-builtins.zh_CN.md#api-input) 在首次导入时就会等待输入，即使调用者只打算使用其中一个计算函数。默认参数的表达式同样在执行[函数定义](python-08-functions.zh_CN.md#section-1)时求值。

循环导入尤其容易受到定义顺序的影响。假定 `a.py` 先从 `b` 导入 `plot`，随后才定义 `scale`。如果 `b.py` 的第一行是 `from a import scale`，此时 `a` 还没有执行到 `scale` 的定义。把 `scale` 移到独立的 `units.py`，让两个模块都从 `units` 导入它，就能解除相互依赖。

可以用下面的 **state.py** 区分共享对象和分别绑定的名称。

```python
values = [1]

def replace():
    global values
    values = [4]
```

在同一目录运行以下 **main.py**。

```python
import state
from state import values

state.values.append(2)
print(values)                   # [1, 2]
state.replace()
print(values, state.values)     # [1, 2] [4]
print(values is state.values)   # False
```

两个模块最初引用同一个列表，所以在两边都能看到追加的元素。`replace` 中的赋值只修改 `state` 的绑定。若要在每次替换后都取得模块当前的列表，每次使用时读取 `state.values` 即可。

**模块属性**　`__name__` 是模块名，`__file__` 记录源文件名。从文件列表运行 `DEMO.py` 时，这两个属性的值分别为 `"DEMO"` 和 `"DEMO.py"`。函数在定义它的模块中查找这些名称。

<a id="section-3"></a>

## 5.3. 两个文件的项目

将以下两个文件放在同一目录。先保存 **arith.py**。

```python
def twice(x):
    return 2 * x
```

用 **main.py** 作为入口，按 F5。调试器在第一条可执行语句暂停时，再按 F5 继续，脚本输出 42。

```python
from arith import twice
print(twice(21))
```

要观察初始化顺序，可将这两个文件的内容分别换成下面的代码。先保存 **arith.py**。

```python
print("load")
factor = 2

def scale(x):
    return factor * x
```

再保存 **main.py**。退出已打开的 SHELL，从入口文件重新运行。

```python
import arith
from arith import factor

print(arith.scale(3))
factor = 5
print(factor, arith.factor)
print(arith.scale(3))
```

在同一次运行中复用已加载的 `arith` 时，输出如下。

```text
load
6
5 2
6
```

`main` 中的赋值仅改变 `main` 的 `factor`。函数 `scale` 在定义它的模块中查找全局名称，故第二次调用仍乘以 2。若两个调用者需要不同的系数，可以把系数改为形参，由各个调用者传入。

<a id="section-4"></a>

## 5.4. 编辑器的依赖收集

按 F5 启动调试时，Emu98 从入口文件开始，递归查找 `import` 和 `from` 语句引用的源模块。函数或条件分支内的导入也参与收集。每个文件只发送一次，文件名匹配不区分大小写。

**边界**　收集过程不执行脚本。运行时拼出的模块名、包目录和桌面安装的软件包不会自动发送。未匹配到文件的名称留给 ROM 的导入器处理。

**参见**　[调试器](python-18-debug.zh_CN.md)说明如何在两个模块之间单步执行。

例如，假设本地目录有 `main.py` 和 `arith.py`，计算器根目录有另一份 `arith.py` 和一个 `units.py`。`main.py` 导入 `arith`，本地 `arith.py` 又导入 `units`。编辑器先选中本地的 `arith.py`，再从计算器补入 `units.py`。若两份 `arith.py` 内容不同，发送前应核对替换提示。

| 导入语句所在文件 | 依赖查找顺序 |
| --- | --- |
| 本地文件 | 先查同目录下已保存的 `.py` 文件，再查计算器存储闪存根目录。 |
| 计算器上的文件 | 只查计算器存储闪存根目录，即使入口文件来自电脑。 |
| 两处都找不到对应文件 | 收集过程继续。只有运行到该语句时，解释器才需要解析这个名称。 |

收集器跳过 `math`、`random` 和 `casioplot` 等内置模块。`.pyi` 文件只提供类型声明，不能用作源模块。相同内容的文件不重复写入。

本地目录中若同时有 `util.py` 和 `Util.py`，两者都匹配 `import util`，计算器只能按这个名称保存其中一份。先在候选文件中选定要发送的版本。随后核对入口文件和各依赖的来源、大小及状态。各项按内容分为新增、替换或未更改。取消选择或取消预览都不会写入文件。只有新增一个文件时可直接发送。

<a id="section-5"></a>

## 5.5. 诊断导入问题

先在新开的 SHELL 中单独执行 `import arith`。若导入成功，再查看 `arith.twice`。这两步可以区分模块查找失败和成员查找失败。这里假定使用第 5.3 节开头定义 `twice` 的版本。

| 现象 | 应检查的内容 |
| --- | --- |
| `import arith` 引发 `ImportError` | 核对当前目录和实际文件名。若异常来自 `arith.py` 内部，继续检查它导入的模块。 |
| `arith.twice` 引发 `AttributeError` | 核对是否发送了含 `twice` 的版本，检查拼写和大小写。 |
| `twice(3)` 引发 `NameError` | 检查当前代码块绑定的是 `arith`、`twice` 还是别名。 |
| 结果仍和修改前相同 | 保存依赖文件，退出原有 SHELL，确认发送目标后重新运行入口。 |

[`ImportError`](python-12-types-exceptions.zh_CN.md#api-ImportError) 还可能来自模块体中更深的一层导入。例如 `main` 导入 `curve`，`curve` 又导入 `units`。即使 `curve.py` 在存储闪存中，缺少 `units.py` 也会使入口文件中的导入操作失败。此时异常报告中的 `curve.py` 行号指向真正需要补齐的依赖，详见[怎样读懂一句错误信息](python-faq-files.zh_CN.md#section-6)。
