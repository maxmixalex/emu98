# 1. 首次运行

[CASIO Python](python.zh_CN.md) » [Python 教程](python-tutorial.zh_CN.md) » 1. 首次运行  |  [上一页](python-tutorial.zh_CN.md)  |  [下一页](python-arithmetic.zh_CN.md)

## 1.1. 计算一个时间间隔

在 PYTHON 的文件列表中按 F4 (SHELL)。在 `>>>` 右侧输入 `367 // 60` 后按 EXE。屏幕显示 `6`。再试 `367 % 60`，得到 `7`。一段 367 秒的记录有 6 个完整的分钟，还余 7 秒。

SHELL 自动显示表达式的结果。文件中的表达式也会求值，但只有显式输出才会显示。按 EXIT 返回文件列表，新建 `clock.py`，输入下列内容。

```python
seconds = 367
minutes = seconds // 60
remaining = seconds % 60
print(minutes, "min", remaining, "s")
```

在编辑器中按 F2 (RUN)。输出是 `6 min 7 s`。`=` 把右侧计算结果绑定到左侧名称。`print` 将各项转换为文本，用空格隔开，输出结束后换行。

## 1.2. 改变输入

将常数改为提示。`input` 始终返回字符串，`int` 把由十进制数字组成的字符串转换为整数。

```python
seconds = int(input("Seconds? "))
print(seconds // 60, seconds % 60)
```

输入 `60`，应得到 `1 0`。输入 `1.5` 时，`int` 无法把带小数点的字符串解释为整数，因此引发 `ValueError`。处理这种情况的方法见[输入检查](python-decisions.zh_CN.md#section-2)。

## 1.3. 练习

把 3 671 秒换算成时、分、秒。先取除以 3 600 的余数，再把余数分成分钟和秒。结果应为 `1 1 11`。检查输入恰好为整小时的情况。
