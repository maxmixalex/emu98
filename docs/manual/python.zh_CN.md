# CASIO Python 语法参考

Emu98 将 `.py` 文件写入存储闪存。**PYTHON** 模式中的 MicroPython 解释器负责运行。本文以 fx-9750GIII 软件手册 3.40 第 14 章的环境为基准。可用模块、语言特性和内存取决于 ROM。

## 语言与标准库

| 查找 | 条目 |
| --- | --- |
| 语句 | [赋值与删除](python-14-statements.zh_CN.md)　[if　for　while](python-05-flow.zh_CN.md)　[try　raise](python-09-errors.zh_CN.md)　[import](python-08-modules.zh_CN.md) |
| 函数 | [def](python-06-functions.zh_CN.md#def)　[return](python-06-functions.zh_CN.md#return)　[lambda](python-06-functions.zh_CN.md#lambda)　[global　nonlocal　yield](python-07-scope.zh_CN.md) |
| 内置函数 | [int　float　str](python-15-builtins.zh_CN.md#int)　[range](python-15-builtins.zh_CN.md#range)　[len　sum　zip](python-15-builtins.zh_CN.md)　[input　print](python-09-errors.zh_CN.md) |
| 容器方法 | [list](python-16-methods.zh_CN.md#list)　[dict](python-16-methods.zh_CN.md#dict)　[str](python-16-methods.zh_CN.md#str)　[切片与复制](python-04-collections.zh_CN.md) |
| 模块 | [math](python-10-math.zh_CN.md#math)　[random](python-10-math.zh_CN.md#random)　[casioplot](python-11-plot.zh_CN.md) |
| 程序编辑器 | [类型分析和 Literal](python-17-types.zh_CN.md#literal)　[项目发送](python-08-modules.zh_CN.md)　[调试](python-13-debug.zh_CN.md) |

**记法**　函数签名中的方括号表示可选部分，箭头后是返回类型。代码块中的方括号按原样输入。标有“编辑器”的特性描述桌面工具，运行时请以当前 ROM 的实现为准。

## 按主题查阅

| 页面 | 查阅内容 |
| --- | --- |
| [文件和入口](python-01-files.zh_CN.md) | 命名、源文件编码、顶层语句和兼容性 |
| [行、缩进和字面量](python-02-lexical.zh_CN.md) | 名称、注释、续行、数字和字符串 |
| [赋值与运算符](python-03-expressions.zh_CN.md) | 解包、结合性、优先级和短路求值 |
| [序列与映射](python-04-collections.zh_CN.md) | str、tuple、list、dict、set、切片和复制 |
| [分支、循环与推导式](python-05-flow.zh_CN.md) | if、for、range、while、break 和 continue |
| [函数与调用](python-06-functions.zh_CN.md) | def、参数绑定、默认值、return 和 lambda |
| [作用域、闭包与对象](python-07-scope.zh_CN.md) | global、nonlocal、class、self 和 yield |
| [模块和依赖](python-08-modules.zh_CN.md) | import、from、as、递归发送和模块缓存 |
| [输入、输出与异常](python-09-errors.zh_CN.md) | print、input、try、except、finally 和 raise |
| [数学与随机数](python-10-math.zh_CN.md) | math、random、单位、定义域和端点 |
| [casioplot 图形接口](python-11-plot.zh_CN.md) | 坐标、颜色、像素读写和文字尺寸 |
| [代码编辑与类型信息](python-12-editor.zh_CN.md) | 补全、签名、跳转、缩放和配色 |
| [跨文件调试](python-13-debug.zh_CN.md) | 断点、单步、调用栈、变量和调试副本 |
| [简单语句与循环](python-14-statements.zh_CN.md) | 目标、赋值顺序、del、pass 与循环的 else |
| [内置函数](python-15-builtins.zh_CN.md) | 转换、范围、聚合、枚举与配对 |
| [容器方法](python-16-methods.zh_CN.md) | 列表、字典和字符串的返回值与副作用 |
| [编辑器类型参考](python-17-types.zh_CN.md) | 返回类型、候选值、导入和固件边界 |
