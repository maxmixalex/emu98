# 减少峰值内存

[CASIO Python](python.zh_CN.md) » [专题指南](python-howto.zh_CN.md) » 减少峰值内存  |  [上一页](python-transform.zh_CN.md)  |  [下一页](python-faq.zh_CN.md)

## 分清存储空间和工作空间

存储闪存保存源文件。解释器还要在运行时分配编译结果、栈帧、容器和字符串。文件能复制到计算器，不能保证其所有中间结果能同时放入内存。检查 `MemoryError` 时应先查找分配失败的位置。

## 按需生成数值

```python
def sumsq(n):
    return sum(i * i for i in range(n))

print(sumsq(10))  # 285
```

若先创建 `[i*i for i in range(n)]`，求和时仍需保留整个列表。生成器表达式逐项提供结果，所需的列表槽位不再随 `n` 增长。整数本身所占的空间仍随位数变化。需要随机访问时，使用列表或者只保存最近的一段数据。

## 保持固定长度的窗口

```python
def moving(data, width):
    if width <= 0:
        raise ValueError("width")
    buf = [0] * width
    total = 0
    n = 0
    for value in data:
        pos = n % width
        total -= buf[pos]
        buf[pos] = value
        total += value
        n += 1
        if n >= width:
            yield total / width

for avg in moving([1, 4, 7, 10, 13], 3):
    print(avg)
```

输出依次为 4、7、10。`pos` 周期性回到 0。覆盖旧值之前先从总和减掉它。输入长度不足一个窗口时，生成器没有输出。

## 查找分配高峰

先用较小的输入复现，再分别增加输入长度和每项的大小。若错误发生在导入图形库时，把与绘图无关的临时列表限制在计算函数内部，只把结果传给绘图函数。多次递归调用会同时保留多层栈帧，简单的逐项遍历可改用循环。
