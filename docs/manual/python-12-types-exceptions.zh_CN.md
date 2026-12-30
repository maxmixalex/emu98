# 内置异常

异常处理器按继承关系匹配。捕获某个基类也会捕获其派生类。异常类可直接在 `except` 子句中使用。见[异常处理器的选择](python-09-errors.zh_CN.md)。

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

所有内置异常的公共基类。

捕获该类也会截获中断计算或终止执行的请求。若需在恢复临时状态后继续传播这些请求，可使用 `finally`。

<a id="api-BaseException.args"></a>

`BaseException.args`

构造异常实例时传入的实参元组。没有实参时为 `()`。例如 `ValueError("period", -1).args` 是 `("period", -1)`。可用 `except ValueError as err:` 将正在处理的实例绑定到 `err`，再读取 `err.args`。

<a id="api-Exception"></a>

`Exception`

普通程序错误的基类。

表达式和语句产生的大多数错误都派生自该类。自定义异常可继承它。若只有某一类失败有相应的恢复方法，处理器应指明该子类。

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

迭代器已耗尽。`for` 捕获它并结束迭代。

直接调用 `next` 时由调用者接收异常。如果后续计算也要读取其他迭代器，只把取值操作放入受保护的语句组，以免把其他迭代器的耗尽误当成输入结束。

<a id="api-GeneratorExit"></a>

`GeneratorExit`

生成器正在关闭。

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

算术异常的基类。

包括 `ZeroDivisionError` 和 `OverflowError`。实数函数的参数超出定义域时也可能引发 `ValueError`，详见[数学函数的定义域与错误](python-13-math.zh_CN.md#section-6)。

<a id="api-ZeroDivisionError"></a>

`ZeroDivisionError`

除数或模数为零。

整除、真除法和整数取余都要求除数非零。计算筛选后的平均值时，应先检查合格项的数量。原列表非空也可能没有合格项。

本机 `math.log(x, 1)` 在换底时除以 `log(1)`，也会引发该异常。相比之下，fx-9860GIII OS 3.50 中 `math.fmod(x, 0)` 的异常类型是 `ValueError`。二者的合法参数范围见 [math](python-13-math.zh_CN.md#section-6)。

<a id="api-OverflowError"></a>

`OverflowError`

结果超出操作允许的表示范围。

检查需要有限表示范围的那一步。一个值即使能用整数保存，也可能超出转换或浮点运算允许的范围。减小显示字段的宽度只能改变输出文本。

<a id="api-LookupError"></a>

`LookupError`

无效下标或键所致异常的基类。

两个常用子类分别对应序列下标和映射键。如果两种缺失的处理方法相同，可捕获该基类。字典查找有明确默认值时，使用 `get` 即可避免缺键异常。

<a id="api-IndexError"></a>

`IndexError`

单项下标超出序列范围。

长度为 `n` 的非空列表允许的单项下标为 `-n` 至 `n - 1`。切片 `a[n:]` 合法且为空。若 `n == 0`，连 `a[-1]` 也会失败。

<a id="api-KeyError"></a>

`KeyError`

映射中没有请求的键。

字符串键 `"1"` 与整数键 `1` 不同。按数字键查找前先转换输入。`set.remove` 收到不存在的元素时也会引发这个异常。

若允许缺键，`d.get(k)` 直接返回 `None`。若 `None` 本身就是一个有意义的值，可用 `k in d` 区分两种情形。`d.pop(k)` 同样要求键存在，传入第二个位置实参可在缺键时返回指定值。

<a id="api-TypeError"></a>

`TypeError`

操作数类型不适用，或函数的实参不能绑定到形参。

例如 `"3" + 1` 混用了文本和算术操作，`next(iter([]), 0)` 则提供了机内不支持的第二个参数。先核对实际操作数和所用签名，再决定是否需要修改输入。

<a id="api-ValueError"></a>

`ValueError`

类型合适但值不合要求，如 `int("abc")`。

带小数点的数字字符串不能直接用 `int` 转换。`range` 的步长为零和 `list.index` 未找到目标也会引发这个异常。受保护的语句组应只包含准备处理失败的操作。

<a id="api-AttributeError"></a>

`AttributeError`

属性查找或赋值失败。

执行 `import math` 后，拼写有误的 `math.squrt` 在属性查找时失败。访问 `math.sqrt` 本身会成功，即使随后因为参数为负数而调用失败。

<a id="api-NameError"></a>

`NameError`

无法解析名称。

执行 `import math as m` 后，局部名称是 `m`。引用 `math` 需要另外的绑定。局部变量若只在部分路径上赋值，沿其他路径读取时也会缺少绑定。

<a id="api-ImportError"></a>

`ImportError`

无法导入模块或指定的成员。

模块可能已经找到并开始执行，随后才因其内部的另一条导入语句而失败。检查异常报告中最内层的文件和行号。本地 `.pyi` 中的声明无法为计算器提供可执行代码。

<a id="api-SyntaxError"></a>

`SyntaxError`

源代码不符合语法。

报告的位置可能是上一段结构无法继续解析的地方。检查前一行是否缺少右引号或右括号。同一错误模块内的异常处理器无法执行。若调用者用 `eval` 编译文本，则可捕获传入文本中的语法错误。

<a id="api-IndentationError"></a>

`IndentationError`

缩进层级不符合语法。

这是 `SyntaxError` 的子类。检查各个需要语句组的语句头之后是否有相应内容，减少缩进时是否回到了已有层级。机内编辑器打开文件时会将一个制表符展开成两个空格。

<a id="api-AssertionError"></a>

`AssertionError`

`assert` 的测试表达式为假。

可选的消息表达式在失败时求值。`assert n >= 0, n` 可报告违规的数值。对于用户能够修正的输入，可用分支和提示符提供重试机会。

<a id="api-MemoryError"></a>

`MemoryError`

分配内存失败。保留大列表时更容易触发此错误。

分配失败的对象可能是中间列表、导入的模块，或旧字符串仍存活时创建的新字符串。如何减少同时存活的对象，见[降低内存峰值](python-memory.zh_CN.md)。

<a id="api-NotImplementedError"></a>

`NotImplementedError`

实现识别操作但没有提供所请求的形式。

例如 `"abc"[::-1]` 对字符串使用非单位步长。同样的步长可用于列表，`"".join(list("abc")[::-1])` 得到 `"cba"`。输入很长时可按逆序下标取值，避免构造副本。

<a id="api-RuntimeError"></a>

`RuntimeError`

不属于更具体类别的运行时错误。

`NotImplementedError` 是其子类。若程序对未实现的操作有专门的替代算法，应把该子类的处理器放在前面。先捕获 `RuntimeError` 也会涵盖这种情形。

<a id="api-OSError"></a>

`OSError`

系统操作失败。

是否引发异常取决于具体操作。计算器上的 `open("missing.txt")` 返回 `None`，围绕这条表达式编写的 `except OSError` 无法检测文件缺失。

<a id="api-EOFError"></a>

`EOFError`

读取时提前遇到输入末尾。

给 `input` 提交空行会得到空串。用空行结束采样时，直接检查 `""`。用户中断执行另有对应的异常 `KeyboardInterrupt`。
