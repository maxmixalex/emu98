# 版本与兼容性

CASIO Python 基于 MicroPython。计算器的操作系统提供解释器和内置模块，Emu98 的程序编辑器在电脑上完成补全与类型检查。两者可识别的语法和库并不完全相同。

<a id="section-1"></a>

## 可用模块

绘图程序可以直接使用 `casioplot`。`turtle` 和 `matplotlib.pyplot` 仅随部分机型提供。

| 机型 | 通用模块 | 扩展绘图模块 |
| --- | --- | --- |
| [[model:fx-9750GIII]] | `builtins`、`math`、`random`、`casioplot` | 无 |
| [[model:fx-9860GIII]] | `builtins`、`math`、`random`、`casioplot` | 无 |
| [[model:Graph 35+E II]] | `builtins`、`math`、`random`、`casioplot` | `turtle`、`matplotlib.pyplot` |

三个机型共用的程序可以用 `casioplot` 逐点绘图。若某个函数依赖扩展绘图库，在函数体内导入该库。这样即使机型缺少该库，仍能加载模块并使用其余功能。

```python
def plot(x, y):
    try:
        from matplotlib import pyplot as plt
    except ImportError:
        for pair in zip(x, y):
            print(pair)
        return
    plt.plot(x, y)
    plt.show()

plot([0, 1, 2], [0, 1, 4])
```

调用者传入两个等长序列。缺少绘图库时程序逐行输出坐标对。`plot` 和 `show` 位于受保护的导入语句之外，绘图过程中发生的异常会传给调用者。

<a id="section-2"></a>

## 从桌面 Python 移植

| 原写法 | 计算器上的结果 | 可选写法 |
| --- | --- | --- |
| `f"x={x}"` | `SyntaxError` | `"x={}".format(x)` |
| `n: int = 0` | `SyntaxError` | `n = 0` |
| `import typing` | `ImportError` | 在电脑端的 `.pyi` 中使用 |
| `"abc"[::-1]` | `NotImplementedError` | `"".join(list("abc")[::-1])` |
| `pow(2, 5, 7)` | `NotImplementedError` | 小指数可写 `(2 ** 5) % 7` |

导入库前先确定实际用到了哪些功能。例如，桌面程序只借助 `statistics` 计算平均数时，非空数列的结果可由 `sum(values) / len(values)` 得到。若原程序还会处理空数据，移植时也应保留相应的分支。

条件分支能推迟导入，不能跳过语法分析。解释器在求条件值之前就要分析 `if` 两个分支的代码。因此要替换整个文件中的格式化字符串字面值，包括计算器上永远不会执行的分支。仅供电脑端检查的类型注解可以移到[存根](python-16-types.zh_CN.md#section-4)。

对测量序列，可把 `enumerate(values)` 改写为 `for i in range(len(values)):`，循环内读取 `values[i]`。若输入是只能遍历一次的迭代器，另设计数器，每读一项就加 1。编号表示原始位置时，被筛掉的读数也占一个编号。

移植中还有一些差别要到运行时才看得出来。例如 `sorted(values, key=abs)` 在比较键相等时可能改变两项的先后次序，`round(1.25, 1)` 和 `"{:.1f}".format(1.25)` 在中点的选择也会不同。若名次相同的记录须按输入顺序排列，可把位置加入[排序键](python-11-builtins.zh_CN.md#api-sorted)。要以显示的结果继续计算，先按规定的位数[舍入数值](python-11-builtins.zh_CN.md#api-round)，再将它转成文本。

<a id="section-3"></a>

## 选择兼容的入口

从机内列表运行 `main.py` 时，解释器以 `main` 为模块名。将调用放在入口脚本顶层，把可重复使用的定义保存在另一个文件中。只在 `__name__ == "__main__"` 时执行的代码在这里不会启动。参见[模块的初始化](python-10-modules.zh_CN.md#section-2)。

<a id="section-4"></a>

## 文档来源

教程、语言参考、库参考、专题指南、编程常见问题和术语表节选并改编自 Python 软件基金会发布的《Python 3.15.3 文档》及其简体中文译本。根据计算器解释器支持的语法和接口作了删节和改写，并补充机内操作、绘图及 Emu98 调试示例。文档版本号指原文版本。

版权声明、PSF 许可证和示例代码许可收录在 **帮助 → 关于 Emu98 → 详情** 的 `Python documentation` 条目中。
