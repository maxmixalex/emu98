# Python 教程

只算一次圆的面积，直接在计算器上输入公式就够了。要用同一组直径算出每个圆的面积、找出最大值，再把结果按大小排列，重新输入公式就颇为费事了。Python 允许把公式命名，和一组数据一起保存。随着问题的变化，可以替换其中一部分，保留其余部分。

本教程介绍 PYTHON 模式所用的语言。有些概念在计算器的其他模式里也有对应物，如列表、函数和坐标系。不过 Python 有自己的名称、对象和运算规则。读者只须熟悉简单的算式和变量。前几章介绍怎样把算式写成程序，中间几章讨论怎样组织数据和代码，最后几章运用这些方法解决数值计算和绘图问题。

在交互记录里，`>>>` 是 SHELL 显示的提示符，紧跟在后面的是输入。另起一行、没有提示符的文字是解释器的回答。程序清单则按文件的原样排印。在 Emu98 中可以将清单直接送入程序编辑器。示例中使用的文件名都以 `.py` 结尾，在同一例中用到的几个文件应放在一起。

要查某条语句的确切含义，请参阅[语言参考](python-language.zh_CN.md)。函数的调用形式、返回值和机型要求列在[库参考](python-library.zh_CN.md)中。

- [1. 首次运行](python-intro.zh_CN.md)
  - [1.1. 分钟和秒](python-intro.zh_CN.md#section-1)
  - [1.2. 名称与赋值](python-intro.zh_CN.md#section-2)
  - [1.3. 依次处理若干个数](python-intro.zh_CN.md#section-3)
  - [1.4. 保存中间结果](python-intro.zh_CN.md#section-4)

- [2. 使用解释器](python-interpreter.zh_CN.md)
  - [2.1. 在提示符后输入命令](python-interpreter.zh_CN.md#section-1)
  - [2.2. 从文件读入程序](python-interpreter.zh_CN.md#section-2)
  - [2.3. 程序结束以后](python-interpreter.zh_CN.md#section-3)
  - [2.4. 文件的表示](python-interpreter.zh_CN.md#section-4)

- [3. 数、字符串和列表](python-arithmetic.zh_CN.md)
  - [3.1. 整数与浮点数](python-arithmetic.zh_CN.md#section-1)
  - [3.2. 用字符表示数据](python-arithmetic.zh_CN.md#section-2)
  - [3.3. 可以改变的序列](python-arithmetic.zh_CN.md#section-3)
  - [3.4. 两个名称和一个列表](python-arithmetic.zh_CN.md#section-4)

- [4. 控制流程](python-decisions.zh_CN.md)
  - [4.1. if 语句](python-decisions.zh_CN.md#section-1)
  - [4.2. for 和 range](python-decisions.zh_CN.md#section-2)
  - [4.3. while 语句](python-decisions.zh_CN.md#section-3)
  - [4.4. 提前结束循环](python-decisions.zh_CN.md#section-4)
  - [4.5. 条件如何组合](python-decisions.zh_CN.md#section-5)

- [5. 定义函数](python-functions.zh_CN.md)
  - [5.1. 形参、实参和返回值](python-functions.zh_CN.md#section-1)
  - [5.2. 默认值和关键字实参](python-functions.zh_CN.md#section-2)
  - [5.3. 修改传入的对象](python-functions.zh_CN.md#section-3)
  - [5.4. 函数也可以作实参](python-functions.zh_CN.md#section-4)
  - [5.5. 传递一组参数](python-functions.zh_CN.md#section-5)

- [6. 数据结构](python-data.zh_CN.md)
  - [6.1. 把列表用作栈](python-data.zh_CN.md#section-1)
  - [6.2. 元组、解包和推导式](python-data.zh_CN.md#section-2)
  - [6.3. 用字典组织数据](python-data.zh_CN.md#section-3)
  - [6.4. 集合和成员关系](python-data.zh_CN.md#section-4)
  - [6.5. 嵌套列表](python-data.zh_CN.md#section-5)

- [7. 模块](python-tmodules.zh_CN.md)
  - [7.1. 第一个模块](python-tmodules.zh_CN.md#section-1)
  - [7.2. 名称从何而来](python-tmodules.zh_CN.md#section-2)
  - [7.3. 第一次导入时](python-tmodules.zh_CN.md#section-3)
  - [7.4. 文件名和模块名](python-tmodules.zh_CN.md#section-4)

- [8. 输入和输出](python-tio.zh_CN.md)
  - [8.1. 字符串的两种表示](python-tio.zh_CN.md#section-1)
  - [8.2. 排列输出](python-tio.zh_CN.md#section-2)
  - [8.3. 从键盘读入数值](python-tio.zh_CN.md#section-3)
  - [8.4. 从文件取得一组数据](python-tio.zh_CN.md#section-4)

- [9. 错误和异常](python-terrors.zh_CN.md)
  - [9.1. 语法错误](python-terrors.zh_CN.md#section-1)
  - [9.2. 执行中的异常](python-terrors.zh_CN.md#section-2)
  - [9.3. 引发和处理异常](python-terrors.zh_CN.md#section-3)
  - [9.4. 清理工作](python-terrors.zh_CN.md#section-4)

- [10. 类](python-tclasses.zh_CN.md)
  - [10.1. 类和实例](python-tclasses.zh_CN.md#section-1)
  - [10.2. 方法怎样取得实例](python-tclasses.zh_CN.md#section-2)
  - [10.3. 类变量和实例变量](python-tclasses.zh_CN.md#section-3)
  - [10.4. 继承](python-tclasses.zh_CN.md#section-4)
  - [10.5. 使新类型适用于已有的操作](python-tclasses.zh_CN.md#section-5)

- [11. 迭代器和生成器](python-titer.zh_CN.md)
  - [11.1. 迭代器所记住的位置](python-titer.zh_CN.md#section-1)
  - [11.2. 用 yield 逐次产生值](python-titer.zh_CN.md#section-2)
  - [11.3. 生成器表达式](python-titer.zh_CN.md#section-3)
  - [11.4. 把几个迭代过程连起来](python-titer.zh_CN.md#section-4)

- [12. 浏览标准库](python-tstdlib.zh_CN.md)
  - [12.1. 数学函数](python-tstdlib.zh_CN.md#section-1)
  - [12.2. 随机选择](python-tstdlib.zh_CN.md#section-2)
  - [12.3. 复数](python-tstdlib.zh_CN.md#section-3)
  - [12.4. 查找可用的模块](python-tstdlib.zh_CN.md#section-4)

- [13. 在屏幕上绘图](python-draw.zh_CN.md)
  - [13.1. 画点和显示画面](python-draw.zh_CN.md#section-1)
  - [13.2. 为读数选择比例尺](python-draw.zh_CN.md#section-2)
  - [13.3. 图像的边界](python-draw.zh_CN.md#section-3)
  - [13.4. 标注与间距](python-draw.zh_CN.md#section-4)
  - [13.5. 按照图形的含义选工具](python-draw.zh_CN.md#section-5)

- [14. 在电脑和计算器之间共享程序](python-tportable.zh_CN.md)
  - [14.1. 先分开计算和显示](python-tportable.zh_CN.md#section-1)
  - [14.2. 语法和模块是两回事](python-tportable.zh_CN.md#section-2)
  - [14.3. 分清入口和公用代码](python-tportable.zh_CN.md#section-3)
  - [14.4. 让文件保持可编辑](python-tportable.zh_CN.md#section-4)

- [15. 浮点运算的误差](python-tfloats.zh_CN.md)
  - [15.1. 哪些小数能精确表示](python-tfloats.zh_CN.md#section-1)
  - [15.2. 从何处开始舍入](python-tfloats.zh_CN.md#section-2)
  - [15.3. 比较两个近似值](python-tfloats.zh_CN.md#section-3)
  - [15.4. 算式的写法也会影响精度](python-tfloats.zh_CN.md#section-4)

- [16. 从一张潮位表到一幅图](python-tide.zh_CN.md)
  - [16.1. 选择数据表示](python-tide.zh_CN.md#section-1)
  - [16.2. 在两次观测之间](python-tide.zh_CN.md#section-2)
  - [16.3. 留出坐标和标题的位置](python-tide.zh_CN.md#section-3)
  - [16.4. 绘制曲线](python-tide.zh_CN.md#section-4)
  - [16.5. 从图回到数据](python-tide.zh_CN.md#section-5)
