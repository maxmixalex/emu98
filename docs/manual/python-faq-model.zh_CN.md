# 机型、图形和工具问题

[CASIO Python](python.zh_CN.md) » [常见问题](python-faq.zh_CN.md) » 机型、图形和工具问题  |  [上一页](python-faq-code.zh_CN.md)  |  [下一页](python-modules.zh_CN.md)

## 为什么导入 turtle 或 pyplot 失败？

在这三款机型的 3.50 和 3.71 系统上，只有 Graph 35+E II 提供这两个接口。使用 `from matplotlib import pyplot`。在 fx-9750GIII 和 fx-9860GIII 上可以用 `casioplot` 实现逐点绘图，见[坐标变换](python-transform.zh_CN.md)。

## 为什么 set_pixel 执行后没有图？

`set_pixel` 只更新缓冲区。检查是否在写入之后调用了 `show_screen`，中间有无再次执行 `clear_screen`。用 `get_pixel` 读回同一点。若得到 `None`，先核对坐标范围。若得到白色，在白底上也看不到该点。

## 为什么反转列表有效，反转字符串却报错？

这两个版本只对部分序列提供非单位步长的切片。`"".join(list(text)[::-1])` 先构造字符列表，再逆序拼接。这个方法会同时分配多个对象。只需倒序逐字处理时，用 `range(len(text)-1, -1, -1)` 产生下标。

## 为什么类型检查通过，运行时却出现 ImportError？

存根 `.pyi` 只描述接口。确认相应模块由 ROM 提供，或存在可发送的同名 `.py` 文件。`typing` 的声明只供编辑器分析，固件没有这个模块。见[静态类型与标注](python-16-types.zh_CN.md)。

## 为什么断点没有停住？

先确认运行的入口和实际导入的模块。将断点移到必定执行的一条赋值语句上。空行和注释没有可执行指令，函数体在调用时才执行。修改依赖后，结束本次调试并从入口重新发送。
