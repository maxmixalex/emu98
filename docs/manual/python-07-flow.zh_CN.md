# 8. 复合语句

复合语句包含其他语句，并控制这些语句的执行。`if`、`while` 和 `for` 用来控制流程。`try` 指定异常处理器或清理代码。`with` 允许在一个语句组的前后执行初始化和清理操作。函数定义和类定义在语法上也属于复合语句。

一条复合语句由一个或多个子句组成。每个子句由子句头和语句组组成。同一复合语句的子句头处于相同的缩进层级，均以关键字开始，以冒号结束。语句组可以是冒号后同一行中的一条或多条简单语句，也可以是其后缩进的一行或多行语句。只有后一种形式允许嵌套复合语句。

```text
suite      ::= simple_stmts | NEWLINE INDENT statement+ DEDENT
if_stmt    ::= "if" test ":" suite ("elif" test ":" suite)* ["else" ":" suite]
while_stmt ::= "while" test ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" iterable ":" suite ["else" ":" suite]
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expression ["as" target]
```

<a id="section-1"></a>

## 8.1. if、elif 与 else

`if` 语句依次对条件表达式求值，直至找到一个真值。执行相应的语句组后，其余子句不再求值或执行。若所有条件均为假，则执行 `else` 子句的语句组（如果存在）。

此前所有条件都为假时，才会计算下一个 `elif` 的条件。因此后续条件可以利用前面已经排除的情形。若写成几条独立的 `if`，各条语句会分别判断，后面的判断能够看到前一个分支对数据的修改。

```python
def first(values):
    if not values:
        return "empty"
    elif values[0] < 0:
        return "negative"
    else:
        return "nonnegative"

print(first([]), first([0]))
```

输入为空时，全程不会做下标运算。若交换前两个判断的顺序，空序列也会执行 `values[0]`，从而引发 `IndexError`。

同一行内，分号分隔的全部简单语句属于同一语句组。在 `if ready: read(); store()` 中，只有 `ready` 为真时才会执行两个调用。若 `store()` 无论如何都要执行，将它另写一行并与 `if` 对齐。

<a id="section-2"></a>

## 8.2. 迭代和提前结束

`while` 在每轮迭代开始前检验条件。条件为真时执行循环体，为假时结束循环。第一次检验就可能为假。

`for` 对 `in` 后的表达式求值一次，并为所得的可迭代对象创建一个迭代器。迭代器每给出一项，解释器就按普通赋值规则将该项赋给目标列表，随后执行循环体。

| 形式 | 规则 |
| --- | --- |
| `for x in seq:` | 依次取可迭代对象中的元素 |
| `range(stop)` | 从 0 到 stop 前一项 |
| `range(start, stop, step)` | 不含 stop。步长默认为 1，可为负，不能为零。 |
| `while test:` | 每轮前判断，为假则退出 |
| `break`　`continue` | 退出最内层循环、跳到下一轮 |

```python
total = 0
for i in range(1, 11):
    if i % 2 == 0:
        continue
    total += i
print(total)  # 25
```

循环的 else 子句只在正常结束时执行。用 break 退出会跳过该子句。

进入 `for` 循环时，可迭代表达式只求值一次。每次成功取出一项，先给目标赋值，再进入语句组。在组内给循环变量重新赋值不会改变迭代器的位置。`while` 则在每次进入循环体前重新检查条件。`continue` 会直接返回条件判断处，推进循环所需的更新必须在跳转前完成。

**循环目标**　`for` 先求出 `in` 右侧表达式的值，取得一个迭代器，再把每次取到的项赋给目标。目标的赋值遵循[解包规则](python-06-statements.zh_CN.md#section-9)。在循环体内给同名变量赋新值不会使迭代器跳项。

```python
rows = [(1, 1010), (2, 945)]
used = []
for number, ms in rows:
    used.append(number)
    number = -1
print(used, number)  # [1, 2] -1
```

第二轮开始时 `number` 接收整数 2。迭代器耗尽后不会再向循环目标赋值，因而结束时仍保留最后一次在循环体内写入的 −1。

**条件循环**　`while` 在进入语句组之前求条件。即使在语句组中修改了条件所依赖的值，本轮剩余的语句也会继续执行，直到抵达组尾或发生控制转移。`continue` 立即回到条件判断，`break` 则结束循环并跳过 `else`。

<a id="section-3"></a>

## 8.3. 循环的 else 子句

当 `while` 的条件为假或 `for` 耗尽迭代器时执行 `else`，即使一次也未进入循环体。通过 `break` 离开时跳过该子句。

```python
n = 17
for d in range(2, n):
    if n % d == 0:
        print(d)
        break
else:
    print("prime")
```

这里假定 `n >= 2`。`n == 2` 时迭代范围为空，立即执行 `else`。`n == 9` 时第一个找到的因数是 3，循环提前退出，跳过 `else`。单独执行 `continue` 不会阻止循环最终执行该子句。从外围函数返回或向外传播异常都会跳过该子句。

多层循环的每个 `else` 只属于与它对齐的循环。若一行中找到了目标，内层 `break` 略过相应的 `else`，执行随后的外层 `break`。若整行都没有找到，内层 `else` 用 `continue` 开始处理下一行。

```python
rows = [[3, 5], [], [7, 8]]
for i in range(len(rows)):
    for j in range(len(rows[i])):
        if rows[i][j] % 2 == 0:
            break
    else:
        continue
    print(i, j)  # 2 1
    break
else:
    print("No even value")
```

空行也算正常耗尽。若所有行都耗尽，或 `rows` 为空，外层的 `else` 才会显示提示。把查找写成函数时，找到目标就 `return i, j` 还可以直接离开两层循环。

<a id="section-4"></a>

## 8.4. with 语句

`with` 语句用上下文管理器封装一组语句的执行。解释器对上下文表达式求值，调用所得对象的 `__enter__` 方法。若有 `as` 子句，将返回值赋给指定的目标。

一旦 `__enter__` 正常返回，解释器就在退出语句组时调用 `__exit__`，包括给 `as` 目标赋值时出错的情形。因异常退出时，`__exit__` 返回真值会抑制该异常。

正常离开时，`__exit__` 在 `self` 之后接收的三个参数均为 `None`。因异常离开时，这些参数描述所发生的异常。返回假值会让异常继续传播。如果 `__enter__` 自身引发异常，受保护的语句组还没开始，该管理器的退出方法不会执行。

```python
class Mark:
    def __enter__(self):
        print("begin")
        return 4

    def __exit__(self, kind, value, trace):
        print("end", kind is None)
        return False

with Mark() as n:
    print(n * n)
```

依次输出 `begin`、`16` 和 `end True`。目标 `n` 接收的是 `__enter__` 的返回值 4。多个管理器从左向右依次进入，退出顺序相反。

多项 `with` 的效果相当于嵌套使用管理器。若第二个管理器在进入时失败，第一个管理器已经成功进入，仍须退出。以下程序记录每一步。

```python
events = []
class Stage:
    def __init__(self, n):
        self.n = n
    def __enter__(self):
        events.append(self.n)
        if self.n == 2:
            raise ValueError
    def __exit__(self, kind, value, trace):
        events.append(-self.n)
        return False

try:
    with Stage(1), Stage(2):
        events.append(0)
except ValueError:
    print(events)  # [1, 2, -1]
```

结果中没有 0，因为语句组没有执行。第二次进入未完成，故也没有 −2。第一个管理器的退出方法返回假值，异常传播到外层 `except`。

<a id="section-5"></a>

## 8.5. 类定义

```text
classdef ::= "class" identifier ["(" [bases] ")"] ":" suite
```

类定义是一条可执行语句。继承列表中的各个表达式须求值为可作为基类的类对象。未指定基类时，类继承自 `object`。类体在新的局部命名空间中执行。类体执行完毕后，以其中的绑定构造类对象，并将类名绑定到该对象。

基类表达式先求值，再执行类体。类体中的赋值创建类属性，`def` 绑定函数。读取实例方法时，属性查找会把实例和函数结合成绑定方法。已取得的绑定方法仍引用原实例，即使保存该实例的名称随后发生改变。

```python
class Meter:
    def __init__(self, x):
        self.x = x
    def read(self):
        return self.x

m = Meter(7)
f = m.read
m.x = 9
m = Meter(2)
print(f(), m.read())  # 9 2
```

`f` 保存的实例既没有在提取方法时复制，也没有被后来的 `m = Meter(2)` 替换。给原实例的 `x` 赋值后，调用 `f` 取得更新后的值。

<a id="section-6"></a>

## 8.6. 类与实例

`class Name(Base):` 可指定基类。实例方法通过第一个参数接收实例，通常命名为 self。初始化方法 `__init__` 在新实例上设置属性。

```python
class Point:
    def __init__(self, x):
        self.x = x

print(Point(3).x)  # 3
```

**参见**　[函数定义](python-08-functions.zh_CN.md)、[try 语句](python-09-errors.zh_CN.md)。

类属性可以提供默认值，直到某个实例定义同名属性。若共享的类属性是可变对象，每个读取它的实例都能修改同一对象。若每个实例都需要独立的历史记录，在 `__init__` 中执行 `self.history = []`。在类体中写 `history = []` 只会在定义类时创建一个列表。

通过实例查找继承的方法时，传给方法的是发起查找的那个实例。即使方法在基类中定义，方法内的 `self.read()` 仍从实例的实际类型取得实现。基类可以因此规定计算的顺序，让派生类决定怎样取得各个量。

```python
class Gauge:
    def doubled(self):
        return 2 * self.read()

class Fixed(Gauge):
    def read(self):
        return 7

g = Fixed()
print(g.doubled())  # 14
```

`Gauge` 里没有 `read` 的定义。类体执行时只建立 `doubled`，实际的属性查找要等到调用这个方法时才发生。直接调用 `Gauge().doubled()` 会在求值 `self.read` 时引发 `AttributeError`。

- [8.7. 函数定义与调用](python-08-functions.zh_CN.md)

- [8.8. 异常](python-09-errors.zh_CN.md)
