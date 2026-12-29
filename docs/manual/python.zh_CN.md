# CASIO Python 文档

本手册介绍 fx-9750GIII、fx-9860GIII 和 Graph 35+E II 的 PYTHON 模式。三个机型使用 MicroPython 解释器。可用的模块取决于机型和系统版本。

要在计算器上试一条表达式，请在 PYTHON 文件列表按 [[key:F4]] (SHELL)。在 `>>>` 后输入 `divmod(367, 60)` 并按 [[key:EXE]]。结果 `(6, 7)` 表示 367 秒中有 6 个整分钟，余 7 秒。要将这段计算保存为程序，参见[首次运行](python-intro.zh_CN.md)。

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
