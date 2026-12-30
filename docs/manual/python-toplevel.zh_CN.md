# 9. 顶层组件

Python 解释器可以从多种源获得输入：从文件列表运行的脚本，以交互方式键入的语句，导入的模块源文件等等。这一章将给出在这些情况下所用的语法。

| 入口 | 输入单位 | 结果 |
| --- | --- | --- |
| 文件列表中的 RUN | 模块 | 执行模块体，然后显示 SHELL |
| SHELL | 一条交互命令 | 显示非 `None` 的表达式结果 |
| `eval` | 表达式 | 返回求得的值 |
| `exec` | 语句序列 | 返回 `None` |

<a id="section-1"></a>

## 9.1. 完整的程序

适用于一个完整 Python 程序的语法即下节所描述的文件输入。

从 PYTHON 文件列表选择一个文件并按 [[key:F1]] (RUN)。例如，运行 `area.py` 时，解释器以 `area` 为模块名执行该文件。该文件的全局命名空间接收其顶层赋值、定义和导入产生的绑定。其他模块有各自的全局命名空间。

```python
from math import pi

def area(r):
    return pi * r ** 2

print(__name__)
print(round(area(2), 3))
```

保存为 `area.py` 并运行。第一行输出 `area`，第二行输出 `12.566`。改名后，第一次输出随之改变。`if __name__ == "__main__":` 下的语句组在这种启动方式下不会执行。需要在多份程序间共用 `area` 时，将定义移到单独的模块中，导入时就不会同时输出这个圆的面积。参见[模块的初始化](python-10-modules.zh_CN.md#section-2)。

`__file__` 记录源文件名。例如在存储闪存根目录运行 `A.py` 时，`__file__` 为 `"A.py"`，`__name__` 为 `"A"`。将同一段定义移入 `areas.py` 后，通过导入取得的函数仍使用定义它的模块的全局命名空间。

<a id="section-2"></a>

## 9.2. 文件输入

所有从非交互式文件读取的输入都具有相同的形式：

```text
file ::= (NEWLINE | statement)* ENDMARKER
```

此语法用于下列几种情况：

- 解析一个完整 Python 程序时（从文件或字符串）；

- 解析一个模块时；

- 解析一个传递给 [`exec()`](python-11-builtins.zh_CN.md#api-exec) 函数的字符串时；

空文件是合法输入。文件结尾结束最后一个逻辑行，并关闭仍处于缩进状态的所有语句组。文件结尾不能补全缺失的语法成分。例如，`if ready:` 后还需要一条语句，未配对的左括号仍需要右括号。

解释器先编译整个模块。若最后一条语句存在语法错误，第一条语句也不会执行。若最后一条语句在执行时才引发异常，此前已经产生的输出和对对象的修改仍有效。文件输入的语法也用于 [exec](python-11-builtins.zh_CN.md#api-exec)。

<a id="section-3"></a>

## 9.3. 交互式输入

交互模式下的输入使用以下语法进行解析：

```text
interactive_input ::= [stmt_list] NEWLINE | compound_stmt NEWLINE | ENDMARKER
```

在文件列表按 [[key:F4]] (SHELL) 进入交互模式。每条输入的命令都是独立的代码块。表达式语句的结果不为 [`None`](python-12-constants.zh_CN.md#api-None) 时，解释器显示该结果。

```pycon
>>> samples = [7, 9]
>>> samples.append(11)
>>> samples
[7, 9, 11]
>>> sum(samples) / len(samples)
9.0
```

赋值语句创建绑定。`append` 修改原列表并返回 `None`，所以第二条命令也没有单独的结果行。下两条命令读取同一会话内的绑定。把相同的四行放入文件时，若要得到相同的输出，应把最后两个表达式分别传给 [print](python-11-builtins.zh_CN.md#api-print)。

会话中的名称在离开 SHELL 后清除。要再次使用含多行语句组的程序，请将它保存在文件中。关于命令历史、行长和中断操作，参见[使用交互式 SHELL](python-shell.zh_CN.md)。

<a id="section-4"></a>

## 9.4. 表达式输入

传递给 [`eval()`](python-11-builtins.zh_CN.md#api-eval) 的字符串参数必须具有以下形式：

```text
eval_input ::= expressions NEWLINE* ENDMARKER
```

[eval](python-11-builtins.zh_CN.md#api-eval) 接受一个表达式列表。一个表达式加上尾随逗号得到单项元组。普通赋值是语句，在此处会引发 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)。[`exec`](python-11-builtins.zh_CN.md#api-exec) 可以执行赋值，但不会把赋给目标的值返回给调用者。

```python
scope = {"r": 3}
print(eval("r, r*r", scope))
result = exec("d = 2*r", scope)
print(result, scope["d"])
```

第一行显示 `(3, 9)`，第二行显示 `None 6`。这两个调用共用同一字典。要把键盘输入的十进制数字转换为整数，可直接使用 [int](python-11-builtins.zh_CN.md#api-int)。

`eval` 的外层调用与字符串里的表达式是两个不同的编译单位。可以在调用者中捕获内部表达式的语法错误。相反，若连外层调用的引号都没有配对，解释器就不会执行到 [`try`](python-09-errors.zh_CN.md#section-2)。

```python
for source in ["3 + 4", "3 +", "5 // 0"]:
    try:
        print(eval(source))
    except SyntaxError:
        print("expression incomplete")
    except ZeroDivisionError:
        print("zero divisor")
```

第一项返回 7，第二项缺少右操作数，在读入表达式时失败。第三项可以完整读入，执行整除时才失败。两个处理器所在的代码块早已编译完成，下一轮迭代仍从读取新的 `source` 开始。
