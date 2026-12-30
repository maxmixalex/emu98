# 8.8. 异常

`try` 语句可为一组语句指定异常处理器和/或清理代码：

```text
raise_stmt ::= "raise" [expression ["from" expression]]
try_stmt   ::= "try" ":" suite (handler+ ["else" ":" suite] ["finally" ":" suite]
             | "finally" ":" suite)
handler    ::= "except" [expression ["as" name]] ":" suite
```

<a id="section-1"></a>

## 8.8.1. 引发异常

如果没有提供表达式，则 `raise` 会重新引发当前正在处理的异常，它也被称为活动的异常。

否则的话，`raise` 会将第一个表达式求值为异常对象。它必须为 [`BaseException`](python-12-types-exceptions.zh_CN.md#api-BaseException) 的子类或实例。如果它是一个类，当需要时会通过不带参数地实例化该类来获得异常的实例。

语法错误在编译代码块时发生，同一代码块中的处理器没有机会执行。

函数可以用异常报告无法给出结果的情况。例如，一组观测值的极差是最大值减最小值。只有一个观测值时极差为零，空序列的极差则没有定义。若两种情况一律返回零，调用方无法区分。

```python
def span(values):
    if not values:
        raise ValueError("empty sample")
    return max(values) - min(values)

for sample in ([9, 5, 8], [4], []):
    try:
        print(span(sample))
    except ValueError:
        print("No data")
```

依次输出三行 `4`、`0` 和 `No data`。第三次调用执行到 `raise` 就结束，既不计算最大值，也不执行外层的 [`print`](python-11-builtins.zh_CN.md#api-print) 调用。

若要把低层错误转换为调用者理解的异常，可在处理器中引发另一异常。外层处理器匹配新异常的类型。`raise ... from ...` 可以显式写出原异常。下例把缺少字段转换为带字段名的 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError)。

```python
def period(record):
    try:
        return record["ms"]
    except KeyError as err:
        raise ValueError("missing ms") from err

try:
    period({})
except ValueError as err:
    print(err.args[0])  # missing ms
```

错误文本由新异常的实参给出。若只需记录一次失败并保留原异常类型，使用不带表达式的 `raise`，见[异常传播](python-09-errors.zh_CN.md#section-3)。

`raise ... from ...` 可用于转换异常类型。新异常的 `args` 包含构造它时传入的实参。计算器上的异常对象不提供 `__cause__` 和 `__context__` 属性。若上层调用者需要字段名，可把字段名作为新异常的实参。没有正在处理的异常时，单独执行 `raise` 引发 [`RuntimeError`](python-12-types-exceptions.zh_CN.md#api-RuntimeError)。

<a id="section-2"></a>

## 8.8.2. try 语句

`try` 语句至少包含一个 `except` 子句或一个 `finally` 子句。可选的 `else` 写在所有异常处理子句之后，且必须有至少一个处理子句。受保护的语句组一旦引发异常，余下语句便不再执行。若有匹配的处理器，控制转入第一个匹配项。

```python
try:
    n = int(input("n? "))
    print(10 / n)
except ValueError:
    print("Integer required")
except ZeroDivisionError:
    print("Zero")
```

输入 `2` 时执行除法并显示商。输入 `0` 时整数转换成功，除法引发 [`ZeroDivisionError`](python-12-types-exceptions.zh_CN.md#api-ZeroDivisionError)。输入 `2.5` 时，[`int`](python-11-builtins.zh_CN.md#api-int) 不能把这串字符当作整数读取，执行转入第一个处理器，除法没有机会执行。

处理器结束后，执行从整条 `try` 语句之后继续。若要在输入有误时重试，须把读取和转换放入循环。使 `try` 只包含转换操作，可以避免把后续计算中的 [`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError) 误认为输入格式错误。

```python
while True:
    text = input("n? ")
    try:
        n = int(text)
    except ValueError:
        print("Try again")
        continue
    break
print(n * n)
```

先输入 `?`，再输入 `6`。第一次显示 `Try again` 并重新提示，第二次退出循环并显示 `36`。

<a id="section-3"></a>

## 8.8.3. 异常传播

当前调用中没有匹配的处理器时，异常退出该函数，在调用表达式处继续传播。求值尚未完成的表达式不产生结果。此前已经完成的操作仍有效，例如已经输出的文本和已经追加到列表的元素。

当一层调用只能补充上下文时，可以记录有问题的数据，再把是否继续的决定交给外层。下例的 `raise` 没有表达式，因而外层仍能按原来的异常类型匹配。

```python
def reading(text):
    try:
        return int(text)
    except ValueError:
        print("Bad:", text)
        raise

total = 0
for text in ("3", "?", "8"):
    try:
        total += reading(text)
    except ValueError:
        continue
print(total)
```

输出为 `Bad: ?` 和 `11`。第二次迭代中，右侧调用未能返回，故 `total` 仍为 3。若把外层的 `try` 移到整个 [`for`](python-07-flow.zh_CN.md#section-2) 之外，错误会使循环提前结束，最后的 `8` 也会被略过。

<a id="section-4"></a>

## 8.8.4. 异常处理器的选择

`except` 子句指定一个或多个异常处理器。当在 [`try`](python-09-errors.zh_CN.md#section-2) 子句中未发生异常时，将不会执行任何异常处理器。当在 `try` 语句块中发生异常时，将启动对异常处理器的搜索。此搜索会依次检查 `except` 子句直至找到与异常相匹配的处理器。不带表达式的 `except` 子句如果存在，则它必须是最后一个；它将匹配任何异常。

对于带有表达式的 `except` 子句，该表达式必须被求值为一个异常类型或是由异常类型组成的元组。引发的异常匹配一个 `except` 子句，其表达式的计算结果为异常对象的类或非虚基类，或包含此类的元组。

如果没有 `except` 子句与异常相匹配，则会在周边代码和唤起栈上继续搜索异常处理器。

如果在对 `except` 子句头部的表达式求值时引发了异常，则对处理器的原始搜索会被取消并在周边代码和调用栈上启动对新异常的搜索（它会被视作是整个 [`try`](python-09-errors.zh_CN.md#section-2) 语句所引发的异常）。

当找到一个匹配的 `except` 子句时，异常将被赋值给该 `except` 子句在 `as` 关键字之后指定的目标，如果存在此关键字的话，并且该 `except` 子句的代码块将被执行。所有 `except` 子句都必须有可执行的代码块。当到达此类代码块的末尾时，通常会转到整个 [`try`](python-09-errors.zh_CN.md#section-2) 语句之后继续执行。 （这意味着如果对同一异常存在两个嵌套的处理器，并且异常发生在内层处理器的 `try` 子句中，则外层处理器将不会处理该异常。）

**else 子句**

如果控制流离开 [`try`](python-09-errors.zh_CN.md#section-2) 子句体时没有引发异常，并且没有执行 [`return`](python-06-statements.zh_CN.md#section-6), [`continue`](python-06-statements.zh_CN.md#section-7) 或 [`break`](python-06-statements.zh_CN.md#section-7) 语句，可选的 `else` 子句将被执行。 `else` 子句中的异常不会由之前的 [`except`](python-09-errors.zh_CN.md#section-2) 子句处理。

```python
def read_number(text):
    try:
        x = int(text)
    except ValueError:
        return None
    else:
        return x * x

print(read_number("7"), read_number("?"))  # 49 None
```

**参见**　[内置异常](python-12-types-exceptions.zh_CN.md)按异常类型列出触发条件。

多个异常需要同一处理方式时，把异常类写成一个元组，例如 `except (ValueError, IndexError):`。若需要查看异常对象，写成 `except ValueError as err:` 后可在处理器中使用 `err`。不带类型的 `except:` 必须放在最后，它也可能截获用户发出的 [`KeyboardInterrupt`](python-12-types-exceptions.zh_CN.md#api-KeyboardInterrupt)。

| 异常发生的位置 | 在哪里继续查找处理器 |
| --- | --- |
| `try` 的语句组 | 从当前语句的第一个 `except` 开始 |
| 已经选中的 `except` 内 | 离开当前语句后向外查找，跳过同级的其他处理器 |
| `else` 内 | 向外查找，同级的 `except` 只保护 `try` 的语句组 |
| `finally` 内 | 新异常向外传播，原来待返回的结果不再交给调用者 |

当 `try`、`except`、`else` 和 `finally` 同时出现时，`except` 只保护 `try` 直接控制的语句组。下表假定处理器和清理语句本身正常完成。

| 离开 `try` 语句组的方式 | `except` | `else` | `finally` 之后 |
| --- | --- | --- | --- |
| 执行到组尾 | 不执行 | 执行 | 继续下一条语句 |
| 引发匹配的异常 | 执行首个匹配项 | 不执行 | 继续下一条语句 |
| 引发其他异常 | 不执行 | 不执行 | 继续传播异常 |
| `return` | 不执行 | 不执行 | 返回已保存的值 |
| `break` 或 `continue` | 不执行 | 不执行 | 完成循环控制转移 |

`except ... as err` 绑定的名称用于本次处理。处理器正常结束时，解释器会删除这个绑定。若后续语句还需要异常中的数据，可在处理器内把 `err.args` 赋给另一个名称。若处理器根本没有执行，那个名称也就不会由这条赋值建立。

<a id="section-5"></a>

## 8.8.5. 清理和控制流

如果存在 `finally`，它将指定一个“清理”处理器。 `try` 子句会被执行，包括任何 `except` 和 `else` 子句。如果在这些子句中发生任何未处理的异常，该异常会被临时保存。 `finally` 子句将被执行。如果存在被保存的异常，它会在 `finally` 子句的末尾被重新引发。

当 [`return`](python-06-statements.zh_CN.md#section-6), [`break`](python-06-statements.zh_CN.md#section-7) 或 [`continue`](python-06-statements.zh_CN.md#section-7) 语句在一个 `try`...`finally` 语句的 [`try`](python-09-errors.zh_CN.md#section-2) 子句的代码块中被执行时，`finally` 子句也会在‘离开时’被执行。

函数的返回值是由最后被执行的 [`return`](python-06-statements.zh_CN.md#section-6) 语句来决定的。由于 `finally` 子句总是会被执行，因此在 `finally` 子句中被执行的 `return` 语句将总是最后被执行的。下面的函数返回“finally”。

```text
def foo():
    try:
        return 'try'
    finally:
        return 'finally'
```

若 `try` 中的语句执行 `return`，先求返回表达式的值，再执行 `finally`，最后把保存的值交给调用方。清理期间发生的新异常会阻止原来的返回。

```python
def result(log):
    try:
        log.append("work")
        return len(log)
    finally:
        log.append("end")

events = []
print(result(events))  # 1
print(events)          # ['work', 'end']
```

`finally` 也适用于临时修改的对象。下面的函数暂时向列表末尾添加一个值，完成计算后恢复列表。`int(text)` 若引发异常，恢复操作仍会执行。

```python
def trial(values, text):
    values.append(0)
    try:
        values[-1] = int(text)
        return sum(values)
    finally:
        values.pop()

a = [3, 5]
print(trial(a, "2"))  # 10
try:
    trial(a, "?")
except ValueError:
    print(a)          # [3, 5]
```

把 `append` 放在 `try` 之前，只有成功添加元素后才需要删除。清理子句中应避免 `return`，否则它会取代正在进行的返回，也可能使调用者错过本应收到的异常。

若暂存的返回值指向可变对象，调用者能看到清理期间对该对象所做的修改。在 `finally` 中重新绑定局部名称，则不改变已暂存的引用。下面的函数依次演示这两种操作。

```python
def finish():
    data = [1]
    try:
        return data
    finally:
        data.append(2)
        data = [3]

print(finish())  # [1, 2]
```

`return` 保存的引用指向进入函数时创建的列表。追加操作修改了该列表。含有 3 的新列表只绑定到局部名称，未作为结果返回。

<a id="section-6"></a>

## 8.8.6. 阅读异常信息

先看最后一行的异常类型。[`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 常见于操作数类型不适用或传参数量不正确，[`ValueError`](python-12-types-exceptions.zh_CN.md#api-ValueError) 则表示类型可以接受而具体值不合要求。再向上找实际执行该操作的文件和行号。若问题来自调用者传入的数据，沿调用栈回到给实参赋值的位置。

| 表达式 | 异常 | 检查方法 |
| --- | --- | --- |
| `next(iter([]), 0)` | `TypeError` | 本机只接受单参数 `next`。用 `try` 捕获 `StopIteration` 后提供默认值。 |
| `next(iter([]))` | `StopIteration` | 调用形式正确，迭代器中没有元素。 |
| `"abc"[::-1]` | `NotImplementedError` | 改成 `"".join(list("abc")[::-1])`，让列表承担反向切片。 |
| `int("2.5")` | `ValueError` | 检查原始输入。只有允许小数时才改用 `float`。 |
