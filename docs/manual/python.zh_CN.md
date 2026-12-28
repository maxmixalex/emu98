# CASIO Python 文档

[CASIO Python](python.zh_CN.md) » 目录　|　[下一页](python-01-files.zh_CN.md)

本手册描述 fx-9750GIII、fx-9860GIII 和 Graph 35+E II 上的 Python 实现。适用版本和机型间的模块差异见[引言](python-01-files.zh_CN.md)。

## 语言参考

- [1. 引言](python-01-files.zh_CN.md)
  - [1.1. 记法](python-01-files.zh_CN.md#section-1)
  - [1.2. 文件约定](python-01-files.zh_CN.md#section-2)
  - [1.3. 解释器配置](python-01-files.zh_CN.md#section-3)

- [2. 词法分析](python-02-lexical.zh_CN.md)
  - [2.1. 行结构](python-02-lexical.zh_CN.md#section-1)
  - [2.2. 标识符和关键字](python-02-lexical.zh_CN.md#section-2)
  - [2.3. 字符串和字节串](python-02-lexical.zh_CN.md#section-3)
  - [2.4. 数字字面值](python-02-lexical.zh_CN.md#section-4)
  - [2.5. 运算符和分隔符](python-02-lexical.zh_CN.md#section-5)

- [3. 数据模型](python-03-collections.zh_CN.md)
  - [3.1. 对象、值与类型](python-03-collections.zh_CN.md#section-1)
  - [3.2. 标准类型层次](python-03-collections.zh_CN.md#section-2)
  - [3.3. 容器与引用](python-03-collections.zh_CN.md#section-3)
  - [3.4. 实例与特殊方法](python-03-collections.zh_CN.md#section-4)

- [4. 执行模型](python-04-scope.zh_CN.md)
  - [4.1. 代码块](python-04-scope.zh_CN.md#section-1)
  - [4.2. 名称的绑定](python-04-scope.zh_CN.md#section-2)
  - [4.3. 名称的解析](python-04-scope.zh_CN.md#section-3)
  - [4.4. 闭包的生命周期](python-04-scope.zh_CN.md#section-4)
  - [4.5. 自由变量](python-04-scope.zh_CN.md#section-5)
  - [4.6. 异常与栈展开](python-04-scope.zh_CN.md#section-6)

- [5. 表达式](python-05-expressions.zh_CN.md)
  - [5.1. 原子与显示式](python-05-expressions.zh_CN.md#section-1)
  - [5.2. 原型](python-05-expressions.zh_CN.md#section-2)
  - [5.3. 算术与移位](python-05-expressions.zh_CN.md#section-3)
  - [5.4. 比较与布尔运算](python-05-expressions.zh_CN.md#section-4)
  - [5.5. 常用运算符，优先级从高到低](python-05-expressions.zh_CN.md#section-5)
  - [5.6. 求值顺序](python-05-expressions.zh_CN.md#section-6)

- [6. 简单语句](python-06-statements.zh_CN.md)
  - [6.1. 赋值目标](python-06-statements.zh_CN.md#section-1)
  - [6.2. 增强赋值](python-06-statements.zh_CN.md#section-2)
  - [6.3. del](python-06-statements.zh_CN.md#section-3)
  - [6.4. pass](python-06-statements.zh_CN.md#section-4)
  - [6.5. assert 语句](python-06-statements.zh_CN.md#section-5)
  - [6.6. return 与 yield 语句](python-06-statements.zh_CN.md#section-6)
  - [6.7. break 与 continue 语句](python-06-statements.zh_CN.md#section-7)
  - [6.8. 其他简单语句](python-06-statements.zh_CN.md#section-8)

- [7. 复合语句](python-07-flow.zh_CN.md)
  - [7.1. if、elif 与 else](python-07-flow.zh_CN.md#section-1)
  - [7.2. 迭代和提前结束](python-07-flow.zh_CN.md#section-2)
  - [7.3. 循环的 else 子句](python-07-flow.zh_CN.md#section-3)
  - [7.4. with 语句](python-07-flow.zh_CN.md#section-4)
  - [7.5. 类定义](python-07-flow.zh_CN.md#section-5)
  - [7.6. 类与实例](python-07-flow.zh_CN.md#section-6)

- [8. 函数定义与调用](python-08-functions.zh_CN.md)
  - [8.1. def](python-08-functions.zh_CN.md#section-1)
  - [8.2. 调用与参数绑定](python-08-functions.zh_CN.md#section-2)
  - [8.3. return](python-08-functions.zh_CN.md#section-3)
  - [8.4. lambda](python-08-functions.zh_CN.md#section-4)
  - [8.5. 默认值与可变参数](python-08-functions.zh_CN.md#section-5)
  - [8.6. 生成器函数](python-08-functions.zh_CN.md#section-6)
  - [8.7. 装饰器](python-08-functions.zh_CN.md#section-7)

- [9. 异常](python-09-errors.zh_CN.md)
  - [9.1. 引发异常](python-09-errors.zh_CN.md#section-1)
  - [9.2. try 语句](python-09-errors.zh_CN.md#section-2)
  - [9.3. 异常传播](python-09-errors.zh_CN.md#section-3)
  - [9.4. 异常处理器的选择](python-09-errors.zh_CN.md#section-4)

- [10. 导入系统](python-10-modules.zh_CN.md)
  - [10.1. import 与 from](python-10-modules.zh_CN.md#section-1)
  - [10.2. 模块的初始化](python-10-modules.zh_CN.md#section-2)
  - [10.3. 两个文件的项目](python-10-modules.zh_CN.md#section-3)
  - [10.4. F5 如何收集依赖](python-10-modules.zh_CN.md#section-4)

## 标准库

- [内置函数](python-11-builtins.zh_CN.md)

- [内置类型](python-12-methods.zh_CN.md)

- [内置异常](python-12-types-exceptions.zh_CN.md)

- [math — 数学函数](python-13-math.zh_CN.md)

- [random — 生成伪随机数](python-13-random.zh_CN.md)

- [casioplot — 像素绘图](python-14-plot.zh_CN.md)

- [turtle — 海龟绘图](python-15-graph.zh_CN.md)

- [matplotlib.pyplot — 统计图与曲线](python-15-pyplot.zh_CN.md)

## 在 Emu98 中开发

- [类型标注](python-16-types.zh_CN.md)

- [编辑器](python-17-editor.zh_CN.md)

- [调试器](python-18-debug.zh_CN.md)

[CASIO Python](python.zh_CN.md) » 目录　|　[下一页](python-01-files.zh_CN.md)
