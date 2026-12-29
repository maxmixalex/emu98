# 专题指南

每篇从具体任务出发，给出适用条件、完整程序和验证结果的方法。需要查询某个函数的实参时可在[库参考](python-library.zh_CN.md)中查找。

- [用二分法求方程的实根](python-roots.zh_CN.md)
  - [选取区间](python-roots.zh_CN.md#section-1)
  - [实现](python-roots.zh_CN.md#section-2)
  - [解释停止条件](python-roots.zh_CN.md#section-3)

- [逐项计算均值和方差](python-sample.zh_CN.md)
  - [要保存的量](python-sample.zh_CN.md#section-1)
  - [检验程序](python-sample.zh_CN.md#section-2)
  - [接收一次性输入](python-sample.zh_CN.md#section-3)

- [把函数图像映射到像素](python-transform.zh_CN.md)
  - [端点和原点](python-transform.zh_CN.md#section-1)
  - [绘制一个周期](python-transform.zh_CN.md#section-2)
  - [裁切和采样](python-transform.zh_CN.md#section-3)

- [减少峰值内存](python-memory.zh_CN.md)
  - [分清存储空间和工作空间](python-memory.zh_CN.md#section-1)
  - [按需生成数值](python-memory.zh_CN.md#section-2)
  - [保持固定长度的窗口](python-memory.zh_CN.md#section-3)
  - [查找分配高峰](python-memory.zh_CN.md#section-4)

<a id="section-1"></a>

## 选择算法

测量程序往往既要计算数值，又要显示图形。选择数据结构之前，先确定每次迭代之后必须保留哪些信息。下面几类任务对状态的要求不同。

| 所求结果 | 计算过程中保留的状态 | 检查方法 |
| --- | --- | --- |
| 连续函数的一个零点 | 两个端点和左端点的函数值符号 | 区间缩到指定宽度之前，两端一直异号 |
| 已读入全部样本的方差 | 计数、均值、离差平方和 | 常量输入得到零方差 |
| 每一列对应的函数值 | 列号和坐标范围 | 最左列和最右列对应指定的两个端点 |
| 最近若干次读数的均值 | 固定长度缓冲区、当前总和、替换位置 | 每个完整窗口的结果与直接求和一致 |

计算全部样本的累计均值无须保留旧读数。移动均值要减去即将移出窗口的值，因此必须保留足够的历史记录来找回它。同样，边界已知的图可以只读取一次数据流。若绘图边界由观测值的最大值和最小值决定，则要再次遍历数据，或保留一份副本。

验证小规模输入时，可以另选一种能手算中间结果的方法。例如，对 `[2, 4, 6, 8]` 计算宽度为 2 的移动均值，依次得到 3、5、7。全部四项的累计均值则为 5。对照这些结果即可辨认程序实际执行的计算。
