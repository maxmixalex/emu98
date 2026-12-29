# 1. 首次运行

<a id="section-1"></a>

## 1.1. 计算一个时间间隔

在 PYTHON 的文件列表中按 [[key:F4]] (SHELL)。在 `>>>` 右侧输入 `367 // 60` 后按 [[key:EXE]]。屏幕显示 `6`。再试 `367 % 60`，得到 `7`。一段 367 秒的记录有 6 个完整的分钟，还余 7 秒。

SHELL 自动显示表达式的结果。文件中的表达式也会求值，但只有显式输出才会显示。按 [[key:EXIT]] 返回文件列表，新建 `clock.py`，输入下列内容。

```python
seconds = 367
minutes = seconds // 60
remaining = seconds % 60
print(minutes, "min", remaining, "s")
```

在编辑器中按 [[key:F2]] (RUN)。输出是 `6 min 7 s`。`=` 把右侧计算结果绑定到左侧名称。`print` 将各项转换为文本，用空格隔开，输出结束后换行。

同时需要商和余数时，可以让 [divmod](python-11-builtins.zh_CN.md#api-divmod) 把两者组成一对，再用两个名称接收。为使余秒总是占两位，在替换字段内写 `:02d`。

```python
for seconds in [59, 60, 367]:
    minutes, rest = divmod(seconds, 60)
    print("{}:{:02d}".format(minutes, rest))
```

输出的三行分别对应输入序列中的三个时间间隔。

```text
0:59
1:00
6:07
```

第一次计算的余数是 59。下一次输入只增加了一秒，分钟数就从 0 变为 1，余秒回到 0。第三次计算得到的余数仍是整数 `7`，前面的零由 [format](python-12-methods.zh_CN.md#api-str.format) 添加。

<a id="section-2"></a>

## 1.2. 改变输入

将常数改为提示。`input` 始终返回字符串，`int` 把由十进制数字组成的字符串转换为整数。

```python
seconds = int(input("Seconds? "))
print(seconds // 60, seconds % 60)
```

输入 `60`，应得到 `1 0`。输入 `1.5` 时，`int` 无法把带小数点的字符串解释为整数，因此引发 `ValueError`。处理这种情况的方法见[输入检查](python-decisions.zh_CN.md#section-2)。

执行 `seconds = seconds + 1` 时，解释器先读出 `seconds` 的值，加 1，再把结果绑定到原名。此前用它算出的其他值保持不变。在同一次 SHELL 会话中依次输入下列各行，输入时略去提示符 `>>>`。

```text
>>> seconds = 59
>>> minutes = seconds // 60
>>> seconds = seconds + 1
>>> minutes
0
>>> seconds // 60
1
```

赋值本身不在 SHELL 中显示结果。最后两行表达式的含义不同。前者读取保存的商，后者重新做除法。在脚本中，把所有用到新输入的计算放到 `input` 调用之后。

<a id="section-3"></a>

## 1.3. 练习

把 3 671 秒换算成时、分、秒。先取除以 3 600 的余数，再把余数分成分钟和秒。结果应为 `1 1 11`。检查输入恰好为整小时的情况。

```python
for seconds in [0, 59, 60, 3599, 3600, 3671]:
    hours, rest = divmod(seconds, 3600)
    minutes, rest = divmod(rest, 60)
    print(hours, minutes, rest)
    assert seconds == hours * 3600 + minutes * 60 + rest
    assert 0 <= minutes < 60 and 0 <= rest < 60
```

[divmod](python-11-builtins.zh_CN.md#api-divmod) 一次返回商和余数。左侧用逗号分开的两个名称分别接收这两个值。第二次赋值先用旧的余数计算，再把新的余数写回 `rest`。3599 秒对应 59 分 59 秒，再加一秒，分、秒两项同时归零。

两条断言分别检验总时长和各字段的取值范围。还原总秒数能发现丢失的余数。范围检查能排除 `0 60 0`，尽管它的总时长恰好也是一小时。这两项检查以非负输入为前提。若要显示负时长，先拆分绝对值，再单独显示负号。
