# 内置异常

在 Python 中，所有异常必须为一个派生自 [`BaseException`](python-12-types-exceptions.zh_CN.md#api-BaseException) 的类的实例。在带有提及一个特定类的 [`except`](python-09-errors.zh_CN.md#section-2) 子句的 [`try`](python-09-errors.zh_CN.md#section-2) 语句中，该子句也会处理任何派生自该类的异常类（但不处理*它*所派生出的异常类）。通过子类化创建的两个不相关异常类永远是不等效的，即使它们具有相同的名称。

本章中列出的内置异常可由解释器或内置函数来生成。除非另有说明，它们都会具有一个提示导致错误详细原因的“关联值”。这可以是一个字符串或由多个信息项（例如一个错误码和一个解释该错误码的字符串）组成的元组。关联值通常会作为参数被传给异常类的构造器。

用户代码可以引发内置异常。这可被用于测试异常处理程序或报告错误条件，“就像” 在解释器引发了相同异常的情况时一样；但是请注意，没有任何机制能防止用户代码引发不适当的错误。

内置异常类可以被子类化以定义新的异常；鼓励程序员从 `Exception` 类或它的某个子类而不是从 `BaseException` 来派生新的异常。

详见[异常处理器的选择](python-09-errors.zh_CN.md#section-4)。

```python
for data in ([], {}):
    try:
        print(data[0])
    except IndexError:
        print("index")
    except LookupError:
        print("key")
```

第一次访问引发 `IndexError`，进入第一个处理器。第二次访问引发 `KeyError`，按基类匹配进入第二个处理器。若交换两个处理器的顺序，两次错误都会由 `LookupError` 处理。沿调用栈查找的规则见[异常传播](python-09-errors.zh_CN.md#section-3)。

**异常层次结构**　缩进一级表示直接派生。`except Exception:` 可以捕获普通运算错误和迭代结束信号。用户中断、关闭生成器和请求结束解释器分别属于另外三个分支。

```text
BaseException
    GeneratorExit
    KeyboardInterrupt
    SystemExit
    Exception
        ArithmeticError
            OverflowError
            ZeroDivisionError
        AssertionError
        AttributeError
        EOFError
        ImportError
        LookupError
            IndexError
            KeyError
        MemoryError
        NameError
        OSError
        RuntimeError
            NotImplementedError
        StopIteration
        SyntaxError
            IndentationError
        TypeError
        ValueError
```

<a id="section-1"></a>

## 基类与控制流

<a id="api-BaseException"></a>

`BaseException`

所有内置异常的基类。它不应该被用户自定义类直接继承 (这种情况请使用 [Exception](python-12-types-exceptions.zh_CN.md#api-Exception))。如果在此类的实例上调用 [`str()`](python-11-builtins.zh_CN.md#api-str)，则会返回实例的参数表示，或者当没有参数时返回空字符串。

捕获该类也会截获中断计算或终止执行的请求。若需在恢复临时状态后继续传播这些请求，可使用 `finally`。

<a id="api-BaseException.args"></a>

`BaseException.args`

传给异常构造器的参数元组。没有实参时为 `()`。例如 `ValueError("period", -1).args` 是 `("period", -1)`。可用 `except ValueError as err:` 将正在处理的实例绑定到 `err`，再读取 `err.args`。

<a id="api-Exception"></a>

`Exception`

所有内置的非系统退出类异常都派生自此类。所有用户自定义异常也应当派生自此类。

可以从 `Exception` 派生自己的异常类，供调用者按类型处理。例如，求非空样本首项的函数可以为缺少观测值的情形定义单独的异常。

```python
class EmptySample(Exception):
    pass

def first(values):
    if not values:
        raise EmptySample("no readings")
    return values[0]

try:
    print(first([]))
except EmptySample:
    print("empty")
```

<a id="api-StopIteration"></a>

`StopIteration`

由内置函数 `next()` 和迭代器的 `__next__()` 方法所引发，用来表示该迭代器不能产生下一项。

`for` 捕获它并结束迭代。

直接调用 `next` 时由调用者接收异常。如果后续计算也要读取其他迭代器，只把取值操作放入受保护的语句组，以免把其他迭代器的耗尽误当成输入结束。

<a id="api-GeneratorExit"></a>

`GeneratorExit`

当一个生成器被关闭时将被引发；参见 [generator.close](python-12-methods.zh_CN.md#api-generator.close)。它直接继承自 `BaseException` 而不是 `Exception`，因为从技术上来说它并不是一个错误。

暂停的生成器可在多次产出之间保留局部状态。把清理代码放入 `finally` 子句，有助于在控制离开生成器时释放临时状态。此异常表示应停止产出新值。

<a id="api-KeyboardInterrupt"></a>

`KeyboardInterrupt`

用户请求中断执行。

脚本执行时按 [[key:AC/ON]] 可请求中断。`except Exception` 不捕获它。无类型的 `except:` 则可能吞掉中断，使输入或计算循环继续执行。输入重试宜捕获预期的转换异常，如 `ValueError`。

<a id="api-SystemExit"></a>

`SystemExit`

解释器收到了终止执行的请求。

该类用于控制执行流程。普通输入和计算错误属于 `Exception` 这一分支。函数正常结束时用 `return` 交付结果，调用者才能继续计算。

<a id="section-2"></a>

## 错误

<a id="api-ArithmeticError"></a>

`ArithmeticError`

此基类用于派生针对各种算术类错误而引发的内置异常：`OverflowError`, `ZeroDivisionError`。

包括 `ZeroDivisionError` 和 `OverflowError`。实数函数的参数超出定义域时也可能引发 `ValueError`，详见[数学函数的定义域与错误](python-13-math.zh_CN.md#section-6)。

<a id="api-ZeroDivisionError"></a>

`ZeroDivisionError`

当除法或取余运算的第二个参数为零时将被引发。关联的值是一个字符串，指明操作数和运算的类型。

整除、真除法和整数取余都要求除数非零。计算筛选后的平均值时，应先检查合格项的数量。原列表非空也可能没有合格项。

换底公式使 `math.log(x, 1)` 的分母为 `log(1)`，因而也会引发此异常。`math.fmod(x, 0)` 则引发 `ValueError`。参见 [math 的定义域和错误](python-13-math.zh_CN.md#section-6)。

<a id="api-OverflowError"></a>

`OverflowError`

当算术运算的结果大到无法表示时将被引发。

检查需要有限表示范围的那一步。一个值即使能用整数保存，也可能超出转换或浮点运算允许的范围。减小显示字段的宽度只能改变输出文本。

<a id="api-LookupError"></a>

`LookupError`

此基类用于派生当映射或序列所使用的键或索引无效时引发的异常：`IndexError`, `KeyError`。

两个常用子类分别对应序列下标和映射键。如果两种缺失的处理方法相同，可捕获该基类。字典查找有明确默认值时，使用 `get` 即可避免缺键异常。

<a id="api-IndexError"></a>

`IndexError`

当序列抽取超出范围时将被引发。 （切片索引会被静默截短到允许的范围；如果指定索引不是整数则 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 会被引发。）

长度为 `n` 的非空列表允许的单项下标为 `-n` 至 `n - 1`。切片 `a[n:]` 合法且为空。若 `n == 0`，连 `a[-1]` 也会失败。

<a id="api-KeyError"></a>

`KeyError`

当在现有键集合中找不到指定的映射（字典）键时将被引发。

字符串键 `"1"` 与整数键 `1` 不同。按数字键查找前先转换输入。`set.remove` 收到不存在的元素时也会引发这个异常。

若允许缺键，`d.get(k)` 直接返回 `None`。若 `None` 本身就是一个有意义的值，可用 `k in d` 区分两种情形。`d.pop(k)` 同样要求键存在，传入第二个位置实参可在缺键时返回指定值。

<a id="api-TypeError"></a>

`TypeError`

当一个操作或函数被应用于类型不适当的对象时将被引发。关联的值是一个字符串，给出有关类型不匹配的详情。

此异常可以由用户代码引发，以表明尝试对某个对象进行的操作不受支持也不应当受支持。如果某个对象应当支持给定的操作但尚未提供相应的实现，所要引发的适当异常应为 [`NotImplementedError`](python-12-types-exceptions.zh_CN.md#api-NotImplementedError)。

传入参数的类型错误 (例如在要求 [`int`](python-11-builtins.zh_CN.md#api-int) 时却传入了 [`list`](python-11-builtins.zh_CN.md#api-list)) 应当导致 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)，但传入参数的值错误 (例如传入要求范围之外的数值) 则应当导致 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。

例如 `"3" + 1` 试图将字符串与整数拼接。计算器的 `next` 只接收一个位置实参，因此 `next(iter([]), 0)` 也会引发 `TypeError`。

<a id="api-ValueError"></a>

`ValueError`

当操作或函数接收到具有正确类型但值不适合的参数，并且情况不能用更精确的异常例如 [`IndexError`](python-12-types-exceptions.zh_CN.md#api-IndexError) 来描述时将被引发。

例如，`int("3.5")` 的实参类型正确，但字符串未表示整数。`range` 的步长为零和 `list.index` 找不到指定元素也会引发此异常。

<a id="api-AttributeError"></a>

`AttributeError`

当属性引用或赋值失败时将被引发。

执行 `import math` 后，拼写有误的 `math.squrt` 在属性查找时失败。访问 `math.sqrt` 本身会成功，即使随后因为参数为负数而调用失败。

<a id="api-NameError"></a>

`NameError`

当某个局部或全局名称未找到时将被引发。此异常仅用于非限定名称。关联的值是一条错误信息，其中包含未找到的名称。

执行 `import math as m` 后，局部名称是 `m`。引用 `math` 需要另外的绑定。局部变量若只在部分路径上赋值，沿其他路径读取时也会缺少绑定。

<a id="api-ImportError"></a>

`ImportError`

当 [`import`](python-10-modules.zh_CN.md#section-1) 语句尝试加载模块遇到麻烦时将被引发。并且当 `from ... import` 中的 "from list" 存在无法找到的名称时也会被引发。

模块可能已经找到并开始执行，随后才因其内部的另一条导入语句而失败。检查异常报告中最内层的文件和行号。本地 `.pyi` 中的声明无法为计算器提供可执行代码。

<a id="api-SyntaxError"></a>

`SyntaxError`

当解析器遇到语法错误时引发。这可以发生在 `import` 语句，对内置函数 `exec()` 或 `eval()` 的调用，或是读取原始脚本或标准输入（也包括交互模式）的时候。

报告的位置可能是上一段结构无法继续解析的地方。检查前一行是否缺少右引号或右括号。同一错误模块内的异常处理器无法执行。若调用者用 `eval` 编译文本，则可捕获传入文本中的语法错误。

<a id="api-IndentationError"></a>

`IndentationError`

与不正确的缩进相关的语法错误的基类。这是 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError) 的一个子类。

这是 `SyntaxError` 的子类。检查各个需要语句组的语句头之后是否有相应内容，减少缩进时是否回到了已有层级。机内编辑器打开文件时会将一个制表符展开成两个空格。

<a id="api-AssertionError"></a>

`AssertionError`

当 [`assert`](python-06-statements.zh_CN.md#section-5) 语句失败时将被引发。

可选的消息表达式在失败时求值。`assert n >= 0, n` 可报告违规的数值。对于用户能够修正的输入，可用分支和提示符提供重试机会。

<a id="api-MemoryError"></a>

`MemoryError`

当一个操作耗尽内存但情况仍可（通过删除一些对象）进行挽救时将被引发。

分配失败的对象可能是中间列表、导入的模块，或旧字符串仍存活时创建的新字符串。如何减少同时存活的对象，见[降低内存峰值](python-memory.zh_CN.md)。

<a id="api-NotImplementedError"></a>

`NotImplementedError`

此异常派生自 [`RuntimeError`](python-12-types-exceptions.zh_CN.md#api-RuntimeError)。在用户自定义的基类中，抽象方法应当在其要求所派生类重写该方法，或是在其要求所开发的类提示具体实现尚待添加时引发此异常。

计算器也用此异常报告不支持的调用形式。

例如 `"abc"[::-1]` 对字符串使用非单位步长。同样的步长可用于列表，`"".join(list("abc")[::-1])` 得到 `"cba"`。输入很长时可按逆序下标取值，避免构造副本。

<a id="api-RuntimeError"></a>

`RuntimeError`

当检测到一个不归属于任何其他类别的错误时将被引发。关联的值是一个指明究竟发生了什么问题的字符串。

`NotImplementedError` 是其子类。若程序对未实现的操作有专门的替代算法，应把该子类的处理器放在前面。先捕获 `RuntimeError` 也会涵盖这种情形。

<a id="api-OSError"></a>

`OSError`

系统操作失败。

是否引发异常取决于具体操作。计算器上的 `open("missing.txt")` 返回 `None`，围绕这条表达式编写的 `except OSError` 无法检测文件缺失。

<a id="api-EOFError"></a>

`EOFError`

读取时提前遇到输入末尾。

给 `input` 提交空行会得到空串。用空行结束采样时，直接检查 `""`。用户中断执行另有对应的异常 `KeyboardInterrupt`。
