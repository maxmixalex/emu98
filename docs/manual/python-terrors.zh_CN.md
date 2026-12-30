# 9. 错误和异常

至此，本教程还未深入介绍错误信息，但如果您尝试过本教程前文中的例子，应该已经看到过一些错误信息。错误可（至少）被分为两种：*语法错误*和*异常*。

<a id="section-1"></a>

## 9.1. 语法错误

语法错误又称解析错误，是学习 Python 时最常见的错误：

```pycon
>>> while True print('Hello world')
SyntaxError: invalid syntax
```

检测出错误的位置不一定是需要修改的位置。在这个例子中，错误在 [`print()`](python-11-builtins.zh_CN.md#api-print) 上被检测到，原因则是在它之前缺少一个冒号 (`':'`)。

即使语句或表达式使用了正确的语法，执行时仍可能触发错误。执行时检测到的错误称为*异常*，异常不一定导致严重的后果：很快我们就能学会如何处理 Python 的异常。大多数异常不会被程序处理，而是显示下列错误信息：

```pycon
>>> 10 * (1/0)
ZeroDivisionError
>>> 4 + spam*3
NameError
>>> '2' + 2
TypeError
```

上例只列出异常类型。错误信息的最后一行说明程序遇到了什么类型的错误。此行其余部分根据异常类型，结合出错原因，说明错误细节。

<a id="section-2"></a>

## 9.2. 异常的处理

可以编写程序处理选定的异常。下例会要求用户一直输入内容，直到输入有效的整数，但允许用户中断程序（按 [[key:AC/ON]]）；注意，用户中断程序会触发 [`KeyboardInterrupt`](python-12-types-exceptions.zh_CN.md#api-KeyboardInterrupt) 异常。

```python
while True:
    try:
        x = int(input("Please enter a number: "))
        break
    except ValueError:
        print("Oops!  That was no valid number.  Try again...")
```

[`try`](python-09-errors.zh_CN.md#section-2) 语句的工作原理如下：

- 首先，执行 try 子句 （`try` 和 `except` 关键字之间的（多行）语句）。
- 如果没有触发异常，则跳过 except 子句，`try` 语句执行完毕。
- 如果在执行 `try` 子句时发生了异常，则跳过该子句中剩下的部分。如果异常的类型与 `except` 关键字后指定的异常相匹配，则会执行 except 子句，然后跳到 try/except 代码块之后继续执行。
- 如果发生的异常与 except 子句中指定的异常不匹配，则它会被传递到外层的 `try` 语句中；如果没有找到处理器，则它是一个未处理异常且执行将停止并输出一条错误消息。

一条 `try` 语句可以有多个 except 子句，以便为不同的异常指定处理器。 但最多只有一个处理器会被执行。 处理器只处理对应 try 子句中发生的异常，而不处理同一 `try` 子句内其他处理器中的异常。

一个 `except` 子句中的类匹配的异常将是该类本身的实例或其所派生的类的实例（但反过来则不可以，列出派生类的 except 子句不会匹配其基类的实例）。例如，下面的代码将依次打印 B, C, D:

```python
class B(Exception):
    pass

class C(B):
    pass

class D(C):
    pass

for cls in [B, C, D]:
    try:
        raise cls()
    except D:
        print("D")
    except C:
        print("C")
    except B:
        print("B")
```

请注意如果颠倒 except 子句的顺序（把 `except B` 放在最前），则会输出 B, B, B，即触发了第一个匹配的 except 子句。

<a id="section-3"></a>

## 9.3. 异常及其参数

发生异常时，它可能具有关联值，即异常*参数*。是否需要参数，以及参数的类型取决于异常的类型。

*except 子句*可能会在异常名称后面指定一个变量。这个变量将被绑定到异常实例，该实例通常会有一个存储参数的 `args` 属性。 为了方便起见，内置异常类型定义了 [`__str__()`](python-03-collections.zh_CN.md#section-4) 来打印所有参数而不必显式地访问 `.args`。

```python
try:
    raise Exception('spam', 'eggs')
except Exception as inst:
    print(type(inst))
    print(inst.args)
    print(inst)
    x, y = inst.args
    print('x =', x)
    print('y =', y)
```

```text
<class 'Exception'>
('spam', 'eggs')
('spam', 'eggs')
x = spam
y = eggs
```

异常处理程序不仅会处理在 try 子句中立刻发生的异常，还会处理在 try 子句中调用（包括间接调用）的函数。例如：

```python
def this_fails():
    x = 1/0
try:
    this_fails()
except ZeroDivisionError as err:
    print('Handling run-time error:', err)
```

```text
Handling run-time error: division by zero
```

<a id="section-4"></a>

## 9.4. 触发异常

[`raise`](python-09-errors.zh_CN.md#section-1) 语句支持强制触发指定的异常。例如：

```pycon
>>> raise NameError('HiThere')
NameError: HiThere
```

[`raise`](python-09-errors.zh_CN.md#section-1) 唯一的参数就是要触发的异常。这个参数必须是异常实例或异常类（派生自 [`BaseException`](python-12-types-exceptions.zh_CN.md#api-BaseException) 类，例如 [`Exception`](python-12-types-exceptions.zh_CN.md#api-Exception) 或其子类）。如果传递的是异常类，将通过调用没有参数的构造函数来隐式实例化：

```text
raise ValueError
```

如果只想判断是否触发了异常，但并不打算处理该异常，则可以使用更简单的 [`raise`](python-09-errors.zh_CN.md#section-1) 语句重新触发异常：

```python
try:
    raise NameError('HiThere')
except NameError:
    print('An exception flew by!')
    raise
```

<a id="section-5"></a>

## 9.5. 用户自定义异常

程序可以通过创建新的异常类命名自己的异常 (Python 类的内容详见[类](python-tclasses.zh_CN.md))。 不论是以直接还是间接的方式，异常都应从 [`Exception`](python-12-types-exceptions.zh_CN.md#api-Exception) 类派生。

异常类可以被定义成能做其他类所能做的任何事，但通常应当保持简单，它往往只提供一些属性，允许相应的异常处理程序提取有关错误的信息。

大多数异常命名都以"Error"结尾，类似标准异常的命名。

```python
class RangeError(Exception):
    pass

def percentage(value):
    if value < 0 or value > 100:
        raise RangeError(value)
    return value / 100

try:
    print(percentage(120))
except RangeError as error:
    print("Out of range:", error.args[0])
```

<a id="section-6"></a>

## 9.6. 定义清理操作

如果存在 [`finally`](python-09-errors.zh_CN.md#section-5) 子句，则 `finally` 子句是 [`try`](python-09-errors.zh_CN.md#section-2) 语句结束前执行的最后一项任务。不论 `try` 语句是否触发异常，都会执行 `finally` 子句。以下内容介绍了几种比较复杂的触发异常情景：

如果执行 `try` 子句期间触发了某个异常，则某个 [`except`](python-09-errors.zh_CN.md#section-2) 子句应处理该异常。如果该异常没有 `except` 子句处理，在 `finally` 子句执行后会被重新触发。

`except` 或 `else` 子句执行期间也会触发异常。同样，该异常会在 `finally` 子句执行之后被重新触发。

如果执行 `try` 语句时遇到 [`break`](python-06-statements.zh_CN.md#section-7)、[`continue`](python-06-statements.zh_CN.md#section-7) 或 [`return`](python-06-statements.zh_CN.md#section-6) 语句，则 `finally` 子句在执行 `break`、`continue` 或 `return` 语句之前执行。

`try` ... `except` 语句具有可选的 else 子句，该子句如果存在，它必须放在所有 except 子句之后。它适用于 try 子句没有引发异常但又必须要执行的代码。

使用 `else` 子句比向 [`try`](python-09-errors.zh_CN.md#section-2) 子句添加额外的代码要好，可以避免意外捕获非 `try` ... `except` 语句保护的代码触发的异常。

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
divide("2", "1")
```

```text
result is 2.0
executing finally clause
division by zero!
executing finally clause
executing finally clause
TypeError
```

如上所示，任何情况下都会执行 [`finally`](python-09-errors.zh_CN.md#section-5) 子句。[`except`](python-09-errors.zh_CN.md#section-2) 子句不处理两个字符串相除触发的 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)，因此会在 `finally` 子句执行后被重新触发。
