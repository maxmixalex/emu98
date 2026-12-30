# 9. 错误和异常

Python 中的错误信息主要涉及语法错误和异常。语法错误在解析源代码时检测到，异常则在执行代码时引发。程序可以选择处理某一类异常，让其他异常继续传播。

<a id="section-1"></a>

## 9.1. 语法错误

语法错误又称解析错误。例如，下面的 `while` 语句在条件之后缺少冒号。

```text
while True print("Hello world")
```

解析器读到 `print` 才确定这行语句不符合语法。报错位置表示解析器检测到错误的地方，实际需要改动的字符可能在它之前。若前一行有未闭合的括号，解释器可能把下一行作为同一表达式的一部分来分析。

程序文件中的语法错误会使整个文件无法开始执行。若要把打印操作写成多行循环，可改为下面的形式。

```python
n = 3
while n > 0:
    print("Hello world")
    n -= 1
```

<a id="section-2"></a>

## 9.2. 异常及其处理

即使语句或表达式使用了正确的语法，执行时仍可能触发错误。执行时检测到的错误称为异常。例如，`10 * (1 / 0)` 引发 `ZeroDivisionError`，`"2" + 2` 引发 `TypeError`，而 `int("2.5")` 引发 `ValueError`。

未处理的异常会终止当前程序。回溯列出发生异常时的调用路径，末尾给出异常类型和相关信息。先查看最内层调用中的出错语句，再沿回溯查找传入的参数。内置异常的含义见[异常类型](python-12-types-exceptions.zh_CN.md)。

可以编写程序处理选定的异常。下面的程序重复读取输入，直到用户输入一个有效的整数。按 [[key:AC/ON]] 引发的 `KeyboardInterrupt` 仍可中断程序。

```python
while True:
    try:
        x = int(input("Integer? "))
        break
    except ValueError:
        print("Invalid integer")
print(x)
```

解释器先执行 `try` 子句。没有触发异常时，跳过 `except` 子句。发生异常时，跳过 `try` 子句中余下的语句。如果异常的类型与 `except` 指定的类型匹配，就执行对应的处理器。这里转换失败会跳过 `break`，处理器执行完毕后开始下一次迭代。

<a id="section-3"></a>

## 9.3. 引发和传播异常

`raise` 语句用于显式引发异常。参数可以是一个异常实例，也可以是一个异常类。下例用 `ValueError` 表示时间间隔超出函数定义域。

```python
def speed(distance, elapsed):
    if elapsed <= 0:
        raise ValueError("nonpositive time")
    return distance / elapsed

for seconds in [40, 0, 25]:
    try:
        value = speed(100, seconds)
    except ValueError as error:
        print(error)
    else:
        print(value)
```

异常处理器也能捕获 `try` 子句所调用的函数中引发的异常。`as error` 将异常实例绑定到 `error`。如果找不到匹配的处理器，异常会传递到外层的 `try` 语句，直至被处理或传出程序。

可选的 `else` 子句必须放在所有 `except` 子句之后，只有 `try` 子句正常执行完毕时才执行。将 `print(value)` 放在 `else` 中，可以避免误将输出时的错误当作 `speed` 报告的输入错误。

同一条 `try` 语句中的处理器按书写顺序匹配，最多执行一个。应把派生异常类放在基类之前。处理器中的无参数 `raise` 重新引发当前异常。

<a id="section-4"></a>

## 9.4. 定义清理操作

`try` 语句还有一个可选的 `finally` 子句，用于定义退出时必须执行的清理操作。无论是否发生异常，离开 `try` 语句前都会执行这个子句。

```python
def divide(x, y):
    try:
        result = x / y
    except ZeroDivisionError:
        print("division by zero!")
    else:
        print("result is", result)
    finally:
        print("executing finally clause")

divide(2, 1)
divide(2, 0)
```

```text
result is 2.0
executing finally clause
division by zero!
executing finally clause
```

若调用 `divide("2", "1")`，除法会引发 `TypeError`。处理器只匹配 `ZeroDivisionError`，所以执行 `finally` 之后，`TypeError` 会继续向调用者传播。`return`、`break` 和 `continue` 转移控制时，也会先执行相应的 `finally` 子句。
