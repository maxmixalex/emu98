# 专题指南

有些计算需要反复求同一个函数的值，有些计算只允许读一遍数据。本组指南分别讨论如何夹逼一个零点、由逐次读数估计方差、为屏幕每一列选取采样位置，以及怎样在有限内存中处理长序列。函数的参数和返回值可在[库参考](python-library.zh_CN.md)中查阅。

- [用二分法求方程的实根](python-roots.zh_CN.md)
  - [选取区间](python-roots.zh_CN.md#section-1)
  - [实现](python-roots.zh_CN.md#section-2)
  - [解释停止条件](python-roots.zh_CN.md#section-3)

- [逐项计算均值和方差](python-sample.zh_CN.md)
  - [要保存的量](python-sample.zh_CN.md#section-1)
  - [从一组观测到两组观测](python-sample.zh_CN.md#section-2)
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

| 所求结果 | 计算过程中保留的状态 | 决定精度或存储量的因素 |
| --- | --- | --- |
| 连续函数的一个零点 | 两个端点和左端点的函数值 | 区间半宽、浮点数能表示的间距 |
| 全部样本的方差 | 计数、均值、离差平方和 | 读数的精度、减法引入的舍入误差 |
| 每一列对应的函数值 | 列号和坐标范围 | 相邻两列间的取样间隔、一行像素代表的高度 |
| 最近若干次读数的均值 | 循环缓冲区、当前总和、替换位置 | 窗口宽度、反复加减引入的误差 |

计算全部样本的累计均值无须保留旧读数。移动均值要减去即将移出窗口的值，因此必须保留足够的历史记录来找回它。同样，边界已知的图可以只读取一次数据流。若绘图边界由观测值的最大值和最小值决定，则要再次遍历数据，或保留一份副本。

测量周期逐渐缩短时，整组读数的平均值描述整段观测，最近三次读数的平均值却能更快反映当前周期。以 `[8, 6, 4, 2]` 为例，前者为 5，后者依次为 6 和 4。如果还要在屏幕上画出这两个移动均值，横坐标可选择窗口的中心或最后一次读数的时刻。中心对应量的测量时间，末端则对应实际取得结果的时间。
