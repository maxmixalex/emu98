# 常见问题

<a id="section-1"></a>

## 辨认出错的操作

用单行脚本 `print(6 * 7)` 检查从选中文件到看见输出的整个过程。若显示 42，换回原来的入口文件，单独检查下一步操作。找到首次偏离预期的位置，就能确定下一项检查的内容。

| 现象 | 单独检查 | 对结果的解释 |
| --- | --- | --- |
| 入口能运行，模块加载失败 | 在同目录开启新会话，运行 `import arith` | 若错误发生在模块内部，可能缺少它进一步导入的依赖 |
| 首次结果正确，第二次不同 | 用相同输入连续调用两次函数 | 检查实参是否被修改、可变默认值和全局状态 |
| 曲线没有显示 | 显示前读回一个已知坐标 | `None` 表示越界，白色表示未着色或已擦除 |
| 数值看似正确但判断失败 | 输出 `type(x)`、`repr(x)` 和转换后的差值 | 分别检查文本转换和舍入 |

若故障与输入顺序有关，保留能复现它的最短输入序列。空序列、单项序列和两个相同的元素能够区分许多边界情形。遇到异常时，根据报告中最后出现的文件和行号定位具体操作，再沿实参追溯到原始输入。

<a id="section-2"></a>

## 从哪里开始排查

文件名不可见、编辑器无法打开程序时，先检查文件格式。能够打开文件而运行出错时，记下最末一行的异常类型，并核对实际运行的是哪个文件。程序没有报错而结果不符合预期时，先缩小输入规模，然后在表达式两侧检查操作数。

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

- [机型、图形和工具问题](python-faq-model.zh_CN.md)
  - [为什么导入 turtle 或 pyplot 失败？](python-faq-model.zh_CN.md#section-1)
  - [为什么 set_pixel 执行后没有图？](python-faq-model.zh_CN.md#section-2)
  - [为什么反转列表有效，反转字符串却报错？](python-faq-model.zh_CN.md#section-3)
  - [为什么类型检查通过，运行时却出现 ImportError？](python-faq-model.zh_CN.md#section-4)
  - [为什么断点没有停住？](python-faq-model.zh_CN.md#section-5)
