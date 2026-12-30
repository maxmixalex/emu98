# 常见问题

<a id="section-1"></a>

## 怎样读懂一句错误信息？

一条导入语句也会执行程序。假定 `main.py` 先执行 `import table`，而 `table.py` 中的第一张表由 `int("1.5")` 计算得来。SHELL 报告的调用经过两个文件，最后一行的异常类型是 `ValueError`。计算器已经找到了 `table.py`，问题出在把带小数的字符串当成整数读入。改变目录或文件名无济于事。

同一句 `import table` 还可能引发 `ImportError`。如果最后列出的源码位置在 `main.py` 的导入行，缺失的可能就是 `table`。如果位置在 `table.py` 中的 `import units`，程序找不到的则是 `units`。`from table import rate` 又多出一步。在模块初始化完成之后，还要从中取出 `rate`。模块中只定义了 `RATE` 也会使这一步失败。

`SyntaxError` 另有含义。解释器还在读程序时就无法继续，指出的常常是第一个无法接在前文之后的符号。前一行末尾遗漏的右括号可能使下一行的赋值看起来像函数实参。详见[语法错误](python-terrors.zh_CN.md#section-1)和[异常传播](python-09-errors.zh_CN.md#section-3)。

<a id="section-2"></a>

## 从哪里开始排查

文件和运行问题涉及机内文件列表、编辑器与 SHELL。编程问题涉及数据表示、名称、返回值和迭代。某个程序在另一台计算器或电脑上运行得好好的，换到本机却导入失败或画不出图时，可查阅机型和工具一组。

- [文件和运行问题](python-faq-files.zh_CN.md)
  - [为什么能在存储管理中看到文件，PYTHON 列表却没有？](python-faq-files.zh_CN.md#section-1)
  - [为什么 RUN 能运行，OPEN 却显示 Invalid Data Size？](python-faq-files.zh_CN.md#section-2)
  - [为什么在电脑上能运行，发送到计算器后缩进出错？](python-faq-files.zh_CN.md#section-3)
  - [为什么修改过的模块仍返回旧值？](python-faq-files.zh_CN.md#section-4)
  - [为什么有函数定义却没有输出？](python-faq-files.zh_CN.md#section-5)

- [编程问题](python-faq-code.zh_CN.md)
  - [为什么 input 得到的 12 加 3 会出错？](python-faq-code.zh_CN.md#section-1)
  - [为什么改一个单元格会改动整列？](python-faq-code.zh_CN.md#section-2)
  - [为什么排序后变量变成 None？](python-faq-code.zh_CN.md#section-3)
  - [为什么同一个迭代器第二次没有值？](python-faq-code.zh_CN.md#section-4)
  - [为什么默认参数会保留上一次调用的内容？](python-faq-code.zh_CN.md#section-5)
  - [为什么小数计算结果与预期稍有差异？](python-faq-code.zh_CN.md#section-6)
  - [为什么在循环中定义的参数各异的 lambda 都返回相同的结果？](python-faq-code.zh_CN.md#section-7)
  - [什么是负数索引？](python-faq-code.zh_CN.md#section-8)
  - [为什么 -22 // 10 会返回 -3？](python-faq-code.zh_CN.md#section-9)

- [机型、图形和工具问题](python-faq-model.zh_CN.md)
  - [为什么导入 turtle 或 pyplot 失败？](python-faq-model.zh_CN.md#section-1)
  - [为什么 set_pixel 执行后没有图？](python-faq-model.zh_CN.md#section-2)
  - [为什么反转列表有效，反转字符串却报错？](python-faq-model.zh_CN.md#section-3)
  - [为什么类型检查通过，运行时却出现 ImportError？](python-faq-model.zh_CN.md#section-4)
  - [为什么断点没有停住？](python-faq-model.zh_CN.md#section-5)
