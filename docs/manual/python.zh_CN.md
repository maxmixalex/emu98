# CASIO Python 参考手册

黑白 GIII 的 CASIO Python 由 MicroPython 1.9.4 移植而来。语言参考手册规定语法和求值规则。标准库参考手册说明计算器提供的对象。末篇说明 Emu98 在桌面上提供的编辑与调试功能。

## Python 语言参考手册

[1. 源文件与执行环境](python-01-files.zh_CN.md)　文件约定、导入即执行、解释器配置

[2. 词法分析](python-02-lexical.zh_CN.md)　标识符与缩进、常量写法、逻辑行

[3. 数据模型与容器](python-03-collections.zh_CN.md)　容器选择、索引和切片、共享和浅复制

[4. 执行模型与名称绑定](python-04-scope.zh_CN.md)　名称查找与赋值、闭包的生命周期、类与实例

[5. 表达式](python-05-expressions.zh_CN.md)　绑定与解包、常用运算符，优先级从高到低、真假与短路

[6. 简单语句](python-06-statements.zh_CN.md)　赋值目标、增强赋值、del

[7. 复合语句](python-07-flow.zh_CN.md)　if、elif 与 else、迭代和提前结束、列表推导式

[8. 函数定义与调用](python-08-functions.zh_CN.md)　def、调用与参数绑定、return

[9. 异常与控制台输入输出](python-09-errors.zh_CN.md)　与控制台交互、try 语句、常见异常

[10. 导入系统](python-10-modules.zh_CN.md)　import 与 from、两个文件的项目、F5 如何收集依赖

## 计算器标准库参考手册

[11. 内置函数](python-11-builtins.zh_CN.md)　int、range、归约和迭代

[12. 内置类型与方法](python-12-methods.zh_CN.md)　list、dict、str

[13. math 与 random 模块](python-13-math.zh_CN.md)　math、random

[14. casioplot 模块](python-14-plot.zh_CN.md)　坐标和颜色、绘图函数

[15. Graph 35+E II 扩展绘图库](python-15-graph.zh_CN.md)　turtle、pyplot

## Emu98 开发环境

[16. 注解与静态分析](python-16-types.zh_CN.md)　函数注解、Literal、运行时限制

[17. 编辑与导航](python-17-editor.zh_CN.md)　在源码中导航、静态类型和运行值、配色方案

[18. 多文件调试](python-18-debug.zh_CN.md)　启动和控制、检查调用栈

## 标记约定

产生式的 `::=` 左侧给出语法类别名。引号内的文字按原样书写。并列表示顺序，`|` 分隔备选项，方括号表示可选部分，`*` 表示零次或多次，`+` 表示至少一次，圆括号用于分组。调用签名中的方括号标出可选参数。程序示例中的方括号则是源码的一部分。

## 参考版本

参见卡西欧 fx-9750GIII、fx-9860GIII 软件用户指南第 14 章 PYTHON。模块表另含 Graph 35+E II。除明确标为编辑器专用的类型外，语法示例面向机内解释器。
