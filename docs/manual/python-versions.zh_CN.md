# 版本与兼容性

[CASIO Python](python.zh_CN.md) » 版本与兼容性  |  [上一页](python.zh_CN.md)  |  [下一页](python-tutorial.zh_CN.md)

机型决定可选库。OS 版本确定固件所带的解释器与内置接口。Emu98 的版本号独立于这两者。

## 版本范围

CASIO 在 fx-9750GIII 与 fx-9860GIII 的 3.50 版软件说明书第 14 章中注明，PYTHON 模式采用移植的 MicroPython 1.9.4。该手册还规定了机内编辑器的文件格式与 SHELL 的操作。下表给出在 Emu98 中分别运行三个机型的 3.50 和 3.71 固件时得到的结果。

| 机型 | 3.50 与 3.71 共有的模块 | 其他绘图接口 |
| --- | --- | --- |
| fx-9750GIII | `builtins`, `math`, `random`, `casioplot` | 无 |
| fx-9860GIII | `builtins`, `math`, `random`, `casioplot` | 无 |
| Graph 35+E II | `builtins`, `math`, `random`, `casioplot` | `turtle`, `matplotlib.pyplot` |

**版本说明**　表中各项在两个版本上的可用性相同。该结论只适用于所列接口。不能据此推断两个版本在精度、内存分配或错误处理上完全相同。

## 从桌面 Python 移植

| 原写法 | 在这两个 OS 版本上 | 可选写法 |
| --- | --- | --- |
| `f"x={x}"` | `SyntaxError` | `"x={}".format(x)` |
| `n: int = 0` | `SyntaxError` | `n = 0` |
| `import typing` | `ImportError` | 在电脑端的 `.pyi` 中使用 |
| `"abc"[::-1]` | `NotImplementedError` | `"".join(list("abc")[::-1])` |
| `pow(2, 5, 7)` | `NotImplementedError` | 小指数可写 `(2 ** 5) % 7` |

导入库前先确定实际用到了哪些功能。例如，桌面程序只借助 `statistics` 计算平均数时，非空数列的结果可由 `sum(values) / len(values)` 得到。若原程序还会处理空数据，移植时也应保留相应的分支。

## 选择兼容的入口

从机内列表运行 `main.py` 时，解释器以 `main` 为模块名。将调用放在入口脚本顶层，把可重复使用的定义保存在另一个文件中。只在 `__name__ == "__main__"` 时执行的代码在这里不会启动。参见[模块的初始化](python-10-modules.zh_CN.md#section-2)。
