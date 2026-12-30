# Python 教程

Python 是一门易于学习、功能强大的编程语言。它提供了高效的高级数据结构，还能简单有效地面向对象编程。Python 优雅的语法和动态类型以及解释型语言的本质，使它成为多数平台上写脚本和快速开发应用的理想语言。

本教程非正式地介绍了 Python 语言和系统的基本概念和特性。 请注意它预期你对于编程的总体概念有基本的了解。 准备好一个 Python 解释器随时上手练习会很有帮助，但所有的示例都是完备自足的，因此本教程也可以离线阅读。

在计算器的 PYTHON 文件列表按 [[key:F4]] (SHELL) 即可进入交互模式。带 `>>>` 的例子是交互记录，`...` 表示续行。多行程序可以在 Emu98 的程序编辑器中打开。计算器和电脑上解释器的差异见[版本与兼容性](python-versions.zh_CN.md)。

有关标准对象与模块的说明，请参阅 [Python 内置对象参考](python-builtins.zh_CN.md)和 [Python 标准库](python-library.zh_CN.md)。[Python 语言参考手册](python-language.zh_CN.md)给出了更正规的语言定义。

本教程对每一个功能的介绍并不完整，甚至没有涉及全部常用功能，只是介绍了 Python 中最值得学习的功能，旨在让读者快速感受一下 Python 的特色。学完本教程的读者可以阅读和编写 Python 模块和程序，也可以继续学习 [Python 标准库](python-library.zh_CN.md)。

- [1. 课前甜点](python-intro.zh_CN.md)

- [2. 使用 Python 的解释器](python-interpreter.zh_CN.md)
  - [2.1. 唤出解释器](python-interpreter.zh_CN.md#section-1)
  - [2.2. 交互模式](python-interpreter.zh_CN.md#section-2)
  - [2.3. 从文件执行脚本](python-interpreter.zh_CN.md#section-3)
  - [2.4. 源文件的字符编码](python-interpreter.zh_CN.md#section-4)

- [3. Python 速览](python-arithmetic.zh_CN.md)
  - [3.1. Python 用作计算器](python-arithmetic.zh_CN.md#section-1)
  - [3.2. 文本](python-arithmetic.zh_CN.md#section-2)
  - [3.3. 列表](python-arithmetic.zh_CN.md#section-3)
  - [3.4. 走向编程的第一步](python-arithmetic.zh_CN.md#section-4)

- [4. 更多控制流工具](python-decisions.zh_CN.md)
  - [4.1. if 语句](python-decisions.zh_CN.md#section-1)
  - [4.2. for 语句](python-decisions.zh_CN.md#section-2)
  - [4.3. range() 函数](python-decisions.zh_CN.md#section-3)
  - [4.4. break 和 continue 语句](python-decisions.zh_CN.md#section-4)
  - [4.5. 循环的 else 子句](python-decisions.zh_CN.md#section-5)
  - [4.6. pass 语句](python-decisions.zh_CN.md#section-6)

- [5. 定义函数](python-functions.zh_CN.md)
  - [5.1. 斐波那契数列](python-functions.zh_CN.md#section-1)
  - [5.2. 默认值参数](python-functions.zh_CN.md#section-2)
  - [5.3. 可变的默认值](python-functions.zh_CN.md#section-3)
  - [5.4. 关键字参数](python-functions.zh_CN.md#section-4)
  - [5.5. 任意实参列表与解包](python-functions.zh_CN.md#section-5)
  - [5.6. Lambda 表达式](python-functions.zh_CN.md#section-6)
  - [5.7. 文档字符串](python-functions.zh_CN.md#section-7)

- [6. 数据结构](python-data.zh_CN.md)
  - [6.1. 列表详解](python-data.zh_CN.md#section-1)
  - [6.2. 用列表实现堆栈和队列](python-data.zh_CN.md#section-2)
  - [6.3. 列表推导式](python-data.zh_CN.md#section-3)
  - [6.4. 嵌套的列表推导式](python-data.zh_CN.md#section-4)
  - [6.5. del 语句](python-data.zh_CN.md#section-5)
  - [6.6. 元组和序列](python-data.zh_CN.md#section-6)
  - [6.7. 集合](python-data.zh_CN.md#section-7)
  - [6.8. 字典](python-data.zh_CN.md#section-8)
  - [6.9. 循环的技巧](python-data.zh_CN.md#section-9)
  - [6.10. 深入条件控制](python-data.zh_CN.md#section-10)
  - [6.11. 序列的比较](python-data.zh_CN.md#section-11)

- [7. 模块](python-tmodules.zh_CN.md)
  - [7.1. 创建模块](python-tmodules.zh_CN.md#section-1)
  - [7.2. 模块详解](python-tmodules.zh_CN.md#section-2)
  - [7.3. 模块的初始化](python-tmodules.zh_CN.md#section-3)
  - [7.4. 模块名和文件名](python-tmodules.zh_CN.md#section-4)

- [8. 输入与输出](python-tio.zh_CN.md)
  - [8.1. str 和 repr](python-tio.zh_CN.md#section-1)
  - [8.2. 字符串的 format() 方法](python-tio.zh_CN.md#section-2)
  - [8.3. 从键盘读取数据](python-tio.zh_CN.md#section-3)
  - [8.4. 从模块读取数据](python-tio.zh_CN.md#section-4)

- [9. 错误和异常](python-terrors.zh_CN.md)
  - [9.1. 语法错误](python-terrors.zh_CN.md#section-1)
  - [9.2. 异常的处理](python-terrors.zh_CN.md#section-2)
  - [9.3. 异常及其参数](python-terrors.zh_CN.md#section-3)
  - [9.4. 触发异常](python-terrors.zh_CN.md#section-4)
  - [9.5. 用户自定义异常](python-terrors.zh_CN.md#section-5)
  - [9.6. 定义清理操作](python-terrors.zh_CN.md#section-6)

- [10. 类](python-tclasses.zh_CN.md)
  - [10.1. 名称和对象](python-tclasses.zh_CN.md#section-1)
  - [10.2. Python 作用域和命名空间](python-tclasses.zh_CN.md#section-2)
  - [10.3. 作用域和命名空间示例](python-tclasses.zh_CN.md#section-3)
  - [10.4. 类定义语法](python-tclasses.zh_CN.md#section-4)
  - [10.5. 类对象](python-tclasses.zh_CN.md#section-5)
  - [10.6. 实例对象](python-tclasses.zh_CN.md#section-6)
  - [10.7. 方法对象](python-tclasses.zh_CN.md#section-7)
  - [10.8. 类和实例变量](python-tclasses.zh_CN.md#section-8)
  - [10.9. 继承](python-tclasses.zh_CN.md#section-9)
  - [10.10. 特殊方法](python-tclasses.zh_CN.md#section-10)

- [11. 迭代器和生成器](python-titer.zh_CN.md)
  - [11.1. 迭代器](python-titer.zh_CN.md#section-1)
  - [11.2. 生成器](python-titer.zh_CN.md#section-2)
  - [11.3. 生成器表达式](python-titer.zh_CN.md#section-3)
  - [11.4. 组合迭代器](python-titer.zh_CN.md#section-4)

- [12. 标准库概览](python-tstdlib.zh_CN.md)
  - [12.1. 数学](python-tstdlib.zh_CN.md#section-1)
  - [12.2. 随机选择](python-tstdlib.zh_CN.md#section-2)
  - [12.3. 复数](python-tstdlib.zh_CN.md#section-3)
  - [12.4. dir() 函数](python-tstdlib.zh_CN.md#section-4)

- [13. 在屏幕上绘图](python-draw.zh_CN.md)
  - [13.1. 绘图缓冲区](python-draw.zh_CN.md#section-1)
  - [13.2. 选择比例尺](python-draw.zh_CN.md#section-2)
  - [13.3. 裁剪与边界](python-draw.zh_CN.md#section-3)
  - [13.4. 标注与间距](python-draw.zh_CN.md#section-4)
  - [13.5. 海龟绘图](python-draw.zh_CN.md#section-5)
  - [13.6. 画笔控制](python-draw.zh_CN.md#section-6)

- [14. 在电脑与计算器之间共享程序](python-tportable.zh_CN.md)
  - [14.1. 以脚本方式执行模块](python-tportable.zh_CN.md#section-1)
  - [14.2. 语法和可选模块](python-tportable.zh_CN.md#section-2)
  - [14.3. 程序入口](python-tportable.zh_CN.md#section-3)
  - [14.4. 计算与显示](python-tportable.zh_CN.md#section-4)
  - [14.5. 源文件的组织](python-tportable.zh_CN.md#section-5)

- [15. 浮点算术：问题和限制](python-tfloats.zh_CN.md)
  - [15.1. 表示性错误](python-tfloats.zh_CN.md#section-1)
  - [15.2. 舍入与累加](python-tfloats.zh_CN.md#section-2)
  - [15.3. 近似值的比较](python-tfloats.zh_CN.md#section-3)
  - [15.4. 相近数相减](python-tfloats.zh_CN.md#section-4)

- [16. 附录](python-tappendix.zh_CN.md)
  - [16.1. 交互模式](python-tappendix.zh_CN.md#section-1)
  - [16.2. 错误处理](python-tappendix.zh_CN.md#section-2)
  - [16.3. 编码风格](python-tappendix.zh_CN.md#section-3)
