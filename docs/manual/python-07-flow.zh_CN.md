# 8. 复合语句

复合语句是包含其它语句（语句组）的语句；它们会以某种方式影响或控制所包含其它语句的执行。通常，复合语句会跨越多行，虽然在某些简单形式下整个复合语句也可能包含于一行之内。

[`if`](python-07-flow.zh_CN.md#section-1), [`while`](python-07-flow.zh_CN.md#section-2) 和 [`for`](python-07-flow.zh_CN.md#section-2) 语句用来实现传统的控制流程构造。 [`try`](python-09-errors.zh_CN.md#section-2) 语句为一组语句指定异常处理和/或清理代码，而 [`with`](python-07-flow.zh_CN.md#section-4) 语句允许在一个代码块周围执行初始化和终结化代码。函数和类定义在语法上也属于复合语句。

一条复合语句由一个或多个‘子句’组成。一个子句则包含一个句头和一个‘句体’。特定复合语句的子句头都处于相同的缩进层级。每个子句头以一个作为唯一标识的关键字开始并以一个冒号结束。子句体是由一个子句控制的一组语句。子句体可以是在子句头的冒号之后与其同处一行的一条或由分号分隔的多条简单语句，或者也可以是在其之后缩进的一行或多行语句。只有后一种形式的子句体才能包含嵌套的复合语句；以下形式是不合法的，这主要是因为无法分清某个后续的 `else` 子句应该属于哪个 `if` 子句：

```text
if test1: if test2: print(x)
```

还要注意的是在这种情形下分号的绑定比冒号更紧密，因此在以下示例中，所有 [`print()`](python-11-builtins.zh_CN.md#api-print) 调用或者都不执行，或者都执行：

```text
if x < y < z: print(x); print(y); print(z)
```

总结：

```text
suite      ::= simple_stmts | NEWLINE INDENT statement+ DEDENT
if_stmt    ::= "if" test ":" suite ("elif" test ":" suite)* ["else" ":" suite]
while_stmt ::= "while" test ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" iterable ":" suite ["else" ":" suite]
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expression ["as" target]
```

请注意语句总是以 `NEWLINE` 结束，之后可能跟随一个 `DEDENT`。还要注意可选的后续子句总是以一个不能作为语句开头的关键字作为开头，因此不会产生歧义（‘悬空的 [`else`](python-07-flow.zh_CN.md#section-1)’问题在 Python 中是通过要求嵌套的 [`if`](python-07-flow.zh_CN.md#section-1) 语句必须缩进来解决的)。

<a id="section-1"></a>

## 8.1. if、elif 与 else

`if` 语句用于有条件的执行：

```text
if_stmt ::= "if" expression ":" suite
         ("elif" expression ":" suite)*
         ["else" ":" suite]
```

它通过对表达式逐个求值直至找到一个真值（请参阅[布尔运算](python-05-expressions.zh_CN.md#section-4)了解真值与假值的定义）在子句体中选择唯一匹配的一个；然后执行该子句体（而且 `if` 语句的其他部分不会被执行或求值）。如果所有表达式均为假值，则 `else` 子句体如果存在就会被执行。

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

输入为空时，全程不会做下标运算。若交换前两个判断的顺序，空序列也会执行 `values[0]`，从而引发 [`IndexError`](python-12-types-exceptions.zh_CN.md#api-IndexError)。

<a id="section-2"></a>

## 8.2. 迭代和提前结束

`while` 语句用于在表达式保持为真的情况下重复地执行：

```text
while_stmt ::= "while" expression ":" suite
            ["else" ":" suite]
```

这将重复地检验表达式，并且如果其值为真就执行第一个子句体；如果表达式值为假（这可能在第一次检验时就发生）则如果 `else` 子句体存在就会被执行并终止循环。

第一个子句体中的 [`break`](python-06-statements.zh_CN.md#section-7) 语句在执行时将终止循环且不执行 `else` 子句体。第一个子句体中的 [`continue`](python-06-statements.zh_CN.md#section-7) 语句在执行时将跳过子句体中的剩余部分并返回检验表达式。

`for` 语句用于对序列（例如字符串、元组或列表）或其他可迭代对象中的元素进行迭代：

```text
for_stmt ::= "for" target_list "in" expression_list ":" suite
          ["else" ":" suite]
```

对 `in` 之后的表达式列表求值一次，得到一个可迭代对象。循环依次把各项赋给目标列表并执行语句体。迭代器耗尽时，执行可选的 `else` 子句。

第一个子句体中的 [`break`](python-06-statements.zh_CN.md#section-7) 语句在执行时将终止循环且不执行 `else` 子句体。第一个子句体中的 [`continue`](python-06-statements.zh_CN.md#section-7) 语句在执行时将跳过子句体中的剩余部分并转往下一项继续执行，或者在没有下一项时转往 `else` 子句执行。

for 循环会对目标列表中的变量进行赋值。这将覆盖之前对这些变量的所有赋值，包括在 for 循环体中的赋值：

```text
for i in range(10):
    print(i)
    i = 5             # 这不会影响 for 循环
                      # 因为它将被 range 对象中的下一个索引
                      # 所覆盖
```

目标列表中的名称在循环结束时不会被删除，但是如果序列为空，则它们将根本不会被循环所赋值。提示：内置类型 [`range()`](python-11-builtins.zh_CN.md#api-range) 代表由整数组成的不可变算术序列。例如，迭代 `range(3)` 将依次产生 0, 1 和 2。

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

循环的 `else` 子句只在正常结束时执行。用 `break` 退出会跳过该子句。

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

当 `while` 的条件为假或 `for` 耗尽迭代器时执行 `else`，即使一次也未进入循环体。通过 [`break`](python-06-statements.zh_CN.md#section-7) 离开时跳过该子句。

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

`with` 语句将代码块的执行过程封装在上下文管理器定义的两个方法调用之间。这允许对普通的 [`try`](python-09-errors.zh_CN.md#section-2)...`except`...[`finally`](python-09-errors.zh_CN.md#section-5) 使用模式进行封装以方便地重用。

带有一个“项目”的 `with` 语句的执行过程如下：

- 对上下文表达式（在 `with_item` 中给出的表达式）进行求值来获得上下文管理器。

- 载入上下文管理器的 `__enter__()` 以便后续使用。

- 载入上下文管理器的 `__exit__()` 以便后续使用。

- 唤起上下文管理器的 `__enter__()` 方法。

- 如果一个目标被包括在 `with` 语句中，则把它赋值为 `__enter__()` 的返回值。

- 执行语句体。

- 唤起上下文管理器的 `__exit__()` 方法。

`with` 语句会保证如果 `__enter__()` 方法未发生错误地返回，则 `__exit__()` 将一定被调用。因此，如果在对目标列表赋值期间发生错误，它将被当作在语句体内部发生的错误来处理。

正常离开时，`__exit__` 在 `self` 之后接收的三个参数均为 [`None`](python-12-constants.zh_CN.md#api-None)。因异常离开时，这些参数描述所发生的异常。返回假值会让异常继续传播。如果 `__enter__` 自身引发异常，受保护的语句组还没开始，该管理器的退出方法不会执行。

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

类定义是一条可执行语句。其中继承列表通常给出基类的列表，列表中的每一项都应当被求值为一个允许子类的类对象。没有继承列表的类默认继承自基类 [`object`](python-11-builtins.zh_CN.md#api-object)；因此：

```text
class Foo:
    pass
```

等价于

```text
class Foo(object):
    pass
```

随后类体将在一个新的执行帧（参见[名称的绑定](python-04-scope.zh_CN.md#section-2)）中被执行，使用新创建的局部命名空间和原有的全局命名空间。 （通常，类体主要包含函数定义。）当类体结束执行时，其执行帧将被丢弃而其局部命名空间会被保存。一个类对象随后会被创建，其基类使用给定的继承列表，属性字典使用保存的局部命名空间。类名称将在原有的局部命名空间中绑定到该类对象。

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

`Gauge` 里没有 `read` 的定义。类体执行时只建立 `doubled`，实际的属性查找要等到调用这个方法时才发生。直接调用 `Gauge().doubled()` 会在求值 `self.read` 时引发 [`AttributeError`](python-12-types-exceptions.zh_CN.md#api-AttributeError)。

- [8.7. 函数定义与调用](python-08-functions.zh_CN.md)

- [8.8. 异常](python-09-errors.zh_CN.md)
