# 机型、图形和工具问题

<a id="section-1"></a>

## 为什么导入 turtle 或 pyplot 失败？

在这三款机型的 3.50 和 3.71 系统上，只有 Graph 35+E II 提供这两个接口。使用 `from matplotlib import pyplot`。在 fx-9750GIII 和 fx-9860GIII 上可以用 `casioplot` 实现逐点绘图，见[坐标变换](python-transform.zh_CN.md)。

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

第一次读回黑色 `(0, 0, 0)`。第二次得到 `None`，因为第 64 行刚好在缓冲区之外。显示成功时，中央附近应有一条宽九个像素的水平标记。先检查这幅小图，再为完整的数据系列加入坐标变换。

<a id="section-3"></a>

## 为什么反转列表有效，反转字符串却报错？

这两个版本只对部分序列提供非单位步长的切片。`"".join(list(text)[::-1])` 先构造字符列表，再逆序拼接。这个方法会同时分配多个对象。只需倒序逐字处理时，用 `range(len(text)-1, -1, -1)` 产生下标。

```python
text = "CASIO"
for i in range(len(text) - 1, -1, -1):
    print(text[i], end="")
print()
```

输出为 `OISAC`。终点 −1 本身不参与遍历，恰好使循环经过下标 0。空字符串的起始下标已经是 −1，因此循环不做下标访问，末次调用只输出换行。

<a id="section-4"></a>

## 为什么类型检查通过，运行时却出现 ImportError？

存根 `.pyi` 只描述接口。确认相应模块由 ROM 提供，或存在可发送的同名 `.py` 文件。`typing` 的声明只供编辑器分析，固件没有这个模块。见[静态类型与标注](python-16-types.zh_CN.md)。

若 `scale.pyi` 声明了 `convert`，即使缺少 `scale.py`，编辑器也能显示该声明。在计算器上先执行 `import scale`，再测试 `scale.convert(3, 2)`。若导入成功，随后却引发 `AttributeError`，说明加载的模块缺少对应成员。对照传入机内的实现和声明即可检查版本是否一致。

<a id="section-5"></a>

## 为什么断点没有停住？

先确认运行的入口和实际导入的模块。将断点移到必定执行的一条赋值语句上。空行和注释没有可执行指令，函数体在调用时才执行。修改依赖后，结束本次调试并从入口重新发送。

若函数只在 `if count:` 内调用，把第一个断点放在条件判断处，第二个放在函数体的可执行行。若只命中第一个断点，先看计数是否为零。两个断点均未命中时，确认入口文件是否为调用方，并检查此前有无异常。停在调用行时，F11 可进入所调用的函数，F10 通常在调用方下一行继续。
