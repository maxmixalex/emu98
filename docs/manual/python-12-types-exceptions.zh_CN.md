# 内置异常

[CASIO Python](python.zh_CN.md) » 内置异常　|　[上一页](python-12-methods.zh_CN.md)　|　[下一页](python-13-math.zh_CN.md)

异常处理器按继承关系匹配。捕获某个基类也会捕获其派生类。异常类可直接在 `except` 子句中使用。见[异常处理器的选择](python-09-errors.zh_CN.md)。

## 基类与控制流

`BaseException`

所有内置异常的公共基类。

`Exception`

普通程序错误的基类。

`StopIteration`

迭代器已耗尽。`for` 捕获它并结束迭代。

`GeneratorExit`

生成器正在关闭。

`KeyboardInterrupt`

用户请求中断执行。

`SystemExit`

解释器收到了终止执行的请求。

## 错误

`ArithmeticError`

算术异常的基类。

`ZeroDivisionError`

除数或模数为零。

`OverflowError`

结果超出操作允许的表示范围。

`LookupError`

无效下标或键所致异常的基类。

`IndexError`

单项下标超出序列范围。

`KeyError`

映射中没有请求的键。

`TypeError`

操作数类型不适用，或函数的实参不能绑定到形参。

`ValueError`

类型合适但值不合要求，如 `int("abc")`。

`AttributeError`

属性查找或赋值失败。

`NameError`

无法解析名称。

`ImportError`

无法导入模块或指定的成员。

`SyntaxError`

源代码不符合语法。

`IndentationError`

缩进层级不符合语法。

`AssertionError`

`assert` 的测试表达式为假。

`MemoryError`

分配内存失败。保留大列表时更容易触发此错误。

`NotImplementedError`

实现识别操作但没有提供所请求的形式。

`RuntimeError`

不属于更具体类别的运行时错误。

`OSError`

系统操作失败。

`EOFError`

读取时提前遇到输入末尾。

[CASIO Python](python.zh_CN.md) » 内置异常　|　[上一页](python-12-methods.zh_CN.md)　|　[下一页](python-13-math.zh_CN.md)
