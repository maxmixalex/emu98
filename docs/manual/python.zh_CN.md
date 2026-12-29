# CASIO Python 文档

本手册适用于 fx-9750GIII、fx-9860GIII 和 Graph 35+E II 的 PYTHON 模式。计算器使用经过裁剪的 MicroPython。选择机型时，先查阅[模块索引](python-modules.zh_CN.md)。

程序是扩展名为 `.py` 的纯文本文件。SHELL 可以直接计算一个表达式，存储的程序则依次执行文件内的语句。以下示例使用三个机型都支持的整数除法、循环和输出操作。

```python
for seconds in [59, 60, 367]:
    minutes, rest = divmod(seconds, 60)
    print("{}:{:02d}".format(minutes, rest))
```

三行输出依次为 `0:59`、`1:00` 和 `6:07`。前两个读数跨过整分钟边界，最后一个读数演示如何把一位数的余秒补齐到两位。脚本需要用 `print` 等操作显式输出结果。若只想在 SHELL 中检验运算，可输入 `divmod(367, 60)` 并按 EXE。

`divmod` 和 `print` 是内置名称，可直接使用。`format` 是点号左边那个字符串的方法。使用 `math` 等模块中的函数时要先导入。参考手册据此按内置名称、方法所属类型和模块分别列出定义。

<a id="section-1"></a>

## 入门

- [版本与兼容性](python-versions.zh_CN.md)
  - 各型号提供的功能、移植旧程序时要检查的语法和接口。
- [Python 教程](python-tutorial.zh_CN.md)
  - 从第一条表达式到可复用的小程序。每节都包含可独立运行的例子和练习。
- [计算器与 Emu98 的使用](python-using.zh_CN.md)
  - 在计算器上编辑文件，使用 SHELL，在电脑上调试多文件程序。

<a id="section-2"></a>

## 参考手册

- [库参考](python-library.zh_CN.md)
  - [内置函数](python-11-builtins.zh_CN.md)、[内置类型](python-12-methods.zh_CN.md)、[内置异常](python-12-types-exceptions.zh_CN.md)以及数值与绘图模块。
- [语言参考](python-language.zh_CN.md)
  - 词法、对象模型、执行规则、表达式、语句与[语法汇总](python-grammar.zh_CN.md)。
- [静态类型与标注](python-16-types.zh_CN.md)
  - 运行时接受的注解、编辑器推断和本地类型存根。

<a id="section-3"></a>

## 专题与常见问题

- [专题指南](python-howto.zh_CN.md)
  - 求根、统计计算、坐标变换和内存使用。
- [常见问题](python-faq.zh_CN.md)
  - 从具体故障和异常找到原因及处理方法。

<a id="section-4"></a>

## 索引与检索

- [模块索引](python-modules.zh_CN.md)
- [总索引](python-index.zh_CN.md)
- [术语表](python-glossary.zh_CN.md)
- [搜索文档](python-search.zh_CN.md)
- [完整目录](python-contents.zh_CN.md)
