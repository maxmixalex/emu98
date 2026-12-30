# 机型、图形和工具问题

<a id="section-1"></a>

## 为什么导入 turtle 或 pyplot 失败？

`ImportError` 表示解释器未能载入指定的模块或名称。`turtle` 和 `matplotlib.pyplot` 可在 [[model:Graph 35+E II]] 上使用，详见[可用模块](python-versions.zh_CN.md#section-1)。支持 `pyplot` 时使用 `from matplotlib import pyplot`。只需绘制点和线时，也可以使用 [`casioplot`](python-transform.zh_CN.md)。

导入模块与给模块取别名是两个步骤。执行 `from matplotlib import pyplot as plt` 后，调用以 `plt.` 开头。此时即使导入成功，随后写 `pyplot.show()` 也会引发 `NameError`。若错误发生在导入行，先确认已加载的机型，再考虑修改成员名。

<a id="section-2"></a>

## 为什么 set_pixel 执行后没有图？

`set_pixel` 只更新缓冲区。检查是否在写入之后调用了 `show_screen`，中间有无再次执行 `clear_screen`。用 `get_pixel` 读回同一点。若得到 `None`，先核对坐标范围。若得到白色，在白底上也看不到该点。

```python
import casioplot as cp

cp.clear_screen()
for x in range(60, 69):
    cp.set_pixel(x, 32)
print(cp.get_pixel(64, 32))
print(cp.get_pixel(64, 64))
cp.show_screen()
```

前一次读取的是正中那条九像素横线上的一点，得到黑色 `(0, 0, 0)`。后一次读取返回 `None`，因为最下面一行的坐标是 63。`get_pixel` 读的是绘图缓冲区，所以即使两条 `print` 都在 `show_screen` 之前，读到的也是刚画好的图。

<a id="section-3"></a>

## 为什么反转列表有效，反转字符串却报错？

计算器上的 MicroPython 只对部分序列提供非单位步长的切片。`"".join(list(text)[::-1])` 先构造字符列表，再逆序拼接。这个方法会同时分配多个对象。只需倒序逐字处理时，用 `range(len(text)-1, -1, -1)` 产生下标。

```python
text = "CASIO"
for i in range(len(text) - 1, -1, -1):
    print(text[i], end="")
print()
```

输出为 `OISAC`。终点 −1 本身不参与遍历，恰好使循环经过下标 0。空字符串的起始下标已经是 −1，因此循环不做下标访问，末次调用只输出换行。

若要比较文本与它的倒序是否相同，可以从两端往中间比较。长度为奇数时中间的字符总与自身相同，无须比较。即使文本很长，循环也只需要一个下标。

```python
def palindrome(s):
    for i in range(len(s) // 2):
        if s[i] != s[-1-i]:
            return False
    return True

print(palindrome("LEVEL"), palindrome("LEVER"))
```

<a id="section-4"></a>

## 为什么类型检查通过，运行时却出现 ImportError？

存根 `.pyi` 只描述接口。确认相应模块由 ROM 提供，或存在可发送的同名 `.py` 文件。`typing` 的声明只供编辑器分析，固件没有这个模块。见[静态类型与标注](python-16-types.zh_CN.md)。

若 `scale.pyi` 声明了 `convert`，即使缺少 `scale.py`，编辑器也能显示这个名字。`import scale` 成功，随后求值 `scale.convert` 却引发 `AttributeError` 时，则已有一份可执行的模块，它没有提供这个属性。常见原因是电脑上的存根与存储闪存中的程序来自不同版本。

<a id="section-5"></a>

## 为什么断点没有停住？

先确认运行的入口和实际导入的模块。将断点移到必定执行的一条赋值语句上。空行和注释没有可执行指令，函数体在调用时才执行。修改依赖后，结束本次调试并从入口重新发送。

若函数只在 `if count:` 内调用，把第一个断点放在条件判断处，第二个放在函数体的可执行行。若只命中第一个断点，先看计数是否为零。两个断点均未命中时，确认入口文件是否为调用方，并检查此前有无异常。停在调用行时，F11 可进入所调用的函数，F10 通常在调用方下一行继续。
