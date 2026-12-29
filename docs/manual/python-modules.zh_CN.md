# 模块索引

<a id="section-1"></a>

## 机内模块

下表按导入名称排序。表中三款机型指 fx-9750GIII、fx-9860GIII、Graph 35+E II，适用版本见[版本与兼容性](python-versions.zh_CN.md)。

| 模块 | 典型写法 | 可用机型 |
| --- | --- | --- |
| [builtins](python-11-builtins.zh_CN.md) | `len(values)` | 三款均有 |
| [casioplot](python-14-plot.zh_CN.md) | `import casioplot as cp` | 三款均有 |
| [math](python-13-math.zh_CN.md) | `from math import pi, sqrt` | 三款均有 |
| [matplotlib.pyplot](python-15-pyplot.zh_CN.md) | `from matplotlib import pyplot as plt` | Graph 35+E II |
| [random](python-13-random.zh_CN.md) | `import random` | 三款均有 |
| [turtle](python-15-graph.zh_CN.md) | `import turtle as t` | Graph 35+E II |

参考条目中的模块名说明对象定义在何处。实际调用的写法取决于导入语句。以下三种写法取得同一个平方根函数，分别建立不同的局部名称。

```python
import math
import math as m
from math import sqrt

print(math.sqrt(9), m.sqrt(9), sqrt(9))
print("sqrt" in dir(m))
```

三次调用都得到 3.0，成员检测得到 `True`。若在某个别名下找不到预期名称，先检查导入语句建立的绑定，再测试实参。单独执行 `from math import sqrt` 不会同时绑定名称 `math`。

<a id="section-2"></a>

## 项目提供的模块

导入 `arith` 时，同目录下的 `arith.py` 可以提供实现。它只属于该项目。内置名称会与同名文件冲突，故宜给项目文件选用其他名称。一个含两个模块的完整例子见[导入系统](python-10-modules.zh_CN.md#section-3)。

导入要完成三个步骤。解释器先找到所需的文件，再执行完顶层语句，最后取得单独指定的成员。对于 `from arith import twice`，缺少 `arith.py` 和缺少 `arith.py` 内部导入的依赖都能导致 `ImportError`。若异常位置在 `arith.py` 文件内部，就说明加载已到达第二步。

例如，项目可附带一个只写了 `scale = 1000` 的 `units.py` 文件。同目录的入口程序用 `import units` 导入，再读取 `units.scale`。若需要电脑端的类型声明，可在源码旁放置 `units.pyi`。PYTHON 运行时使用的实现仍是 `units.py`。
