# 模块索引

[CASIO Python](python.zh_CN.md) » 模块索引  |  [上一页](python-faq-model.zh_CN.md)  |  [下一页](python-index.zh_CN.md)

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

## 项目提供的模块

导入 `arith` 时，同目录下的 `arith.py` 可以提供实现。它只属于该项目。内置名称会与同名文件冲突，故宜给项目文件选用其他名称。一个含两个模块的完整例子见[导入系统](python-10-modules.zh_CN.md#section-3)。
