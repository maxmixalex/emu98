# 1. 首次运行

秒表上有一项十分普通的功能，叫做计圈。按一下键，秒表记下从出发到此刻所用的时间，计时却不会中断。假如前三次记录依次为 63、127 和 188 秒，哪一圈跑得最快？

这道题只要做两次减法。若一次比赛有二十圈，想知道每一圈的用时，又想把同样的算法用于别人的成绩，在纸上抄写数字就麻烦多了。先从一个与计时有关的小问题开始，看看 Python 怎样表示一次计算，再把它用在所有圈上。

<a id="section-1"></a>

## 1.1. 分钟和秒

在 PYTHON 的文件列表中按 [[key:F4]] (SHELL)。在 `>>>` 右侧输入 `367 // 60` 后按 [[key:EXE]]。屏幕显示 `6`。再试 `367 % 60`，得到 `7`。一段 367 秒的记录有 6 个完整的分钟，还余 7 秒。

SHELL 自动显示表达式的结果。文件中的表达式也会求值，但只有显式输出才会显示。按 [[key:EXIT]] 返回文件列表，再按 [[key:F3]] (NEW)。键入 `clock` 并按 [[key:EXE]]，计算器会补上后缀 `.py`。在编辑器中输入下列内容。

```python
seconds = 367
minutes = seconds // 60
remaining = seconds % 60
print(minutes, "min", remaining, "s")
```

在编辑器中按 [[key:F2]] (RUN)。若出现保存提示，按 [[key:F1]] (Yes)。输出是 `6 min 7 s`。`=` 把右侧计算结果绑定到左侧名称。`print` 将各项转换为文本，用空格隔开，输出结束后换行。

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

## 1.2. 名称与赋值

如果每次都要打开文件去改那一行 `seconds = 367`，这个程序还不如直接在 SHELL 里做除法方便。可以让程序停下来等一个数。`input` 显示括号中的提示，读入一行后将它作为字符串交给 `int`。后者把表示十进制整数的字符串转换成数。

```python
seconds = int(input("Seconds? "))
print(seconds // 60, seconds % 60)
```

输入 `60` 时，商为 1，余数为 0，程序显示 `1 0`。输入 `1.5` 时，`int` 无法把带小数点的字符串解释为整数，因此引发 `ValueError`。处理这种情况的方法见[输入检查](python-terrors.zh_CN.md#section-2)。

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

## 1.3. 依次处理若干个数

回到计圈问题。方括号把逗号分隔的几个数合成一个列表。可以把列表赋给一个名称，也可以直接写在 `for` 语句中。这里取 `splits` 这个名字，以便一眼看出哪些数要随比赛而变。

```python
splits = [63, 127, 188]
previous = 0
for current in splits:
    seconds = current - previous
    print(seconds)
    previous = current
```

`for` 每次取出一个读数，称它为 `current`，随后执行下面缩进的三行。第一次取出的数是 63。出发时计时器从零开始，所以第一圈的用时正好就是这个读数。到下一轮，`current` 变成 127，`previous` 仍然是上一次记下的 63。第二圈用了 64 秒。最后一次相减，188 减 127 得 61，因而第三圈最快。

这里有两处容易忽略的细节。`previous = 0` 只执行一次，放在循环里就失去了记住上一圈的作用。`previous = current` 则必须等到相减之后才执行，否则两个数总是相等。Python 用缩进表示哪些语句要一起反复执行。因此，行首的空格也属于程序。

<a id="section-4"></a>

## 1.4. 保存中间结果

上面的程序一面算，一面显示。若想把跑得最快的一圈单独列在末尾，就需要把算出的用时留在手边。空列表写作 `[]`。列表有一个名为 `append` 的方法，`laps.append(x)` 把 `x` 添在 `laps` 末尾。

```python
splits = [63, 127, 188]
previous = 0
laps = []
for current in splits:
    laps.append(current - previous)
    previous = current

print(laps)
print("Best:", min(laps))
```

最后两行已退回左边界。执行到这里，全部成绩都在列表里了，`min` 从中选出最小的一项。若要显示总时间，可以再写 `print(sum(laps))`。把不同的操作施于同一批数，原来的循环无须改动。

```text
[63, 64, 61]
Best: 61
```
