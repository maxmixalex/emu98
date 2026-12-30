# 4. 更多控制流工具

除了刚介绍的 [`while`](python-07-flow.zh_CN.md#section-2) 语句，Python 还提供了其他控制流程的工具。本章将依次介绍条件判断、迭代和循环控制。

<a id="section-1"></a>

## 4.1. if 语句

最让人耳熟能详的语句应当是 [`if`](python-07-flow.zh_CN.md#section-1) 语句：

```python
x = int(input("Please enter an integer: "))
if x < 0:
    x = 0
    print('Negative changed to zero')
elif x == 0:
    print('Zero')
elif x == 1:
    print('Single')
else:
    print('More')
```

```text
Please enter an integer: 42
More
```

可有零个或多个 [`elif`](python-07-flow.zh_CN.md#section-1) 部分，[`else`](python-07-flow.zh_CN.md#section-1) 部分也是可选的。关键字 '`elif`' 是 'else if' 的缩写，用于避免过多的缩进。`if` ... `elif` ... `elif` ... 序列可以当作其它语言中 `switch` 或 `case` 语句的替代品。

<a id="section-2"></a>

## 4.2. for 语句

Python 的 [`for`](python-07-flow.zh_CN.md#section-2) 语句与 C 或 Pascal 中的不同。Python 的 `for` 语句不迭代算术递增数值（如 Pascal），或是给予用户定义迭代步骤和结束条件的能力（如 C），而是在列表或字符串等任意序列的元素上迭代，按它们在序列中出现的顺序。 例如：

```python
words = ['cat', 'window', 'defenestrate']
for w in words:
    print(w, len(w))
```

```text
cat 3
window 6
defenestrate 12
```

很难正确地在迭代多项集的同时修改多项集的内容。更简单的方法是迭代多项集的副本或者创建新的多项集：

```python
users = {'Hans': 'active', 'Eleonore': 'inactive', 'Keitaro': 'active'}

for user, status in users.copy().items():
    if status == 'inactive':
        del users[user]

active_users = {}
for user, status in users.items():
    if status == 'active':
        active_users[user] = status
```

<a id="section-3"></a>

## 4.3. range() 函数

内置函数 [`range()`](python-11-builtins.zh_CN.md#api-range) 用于生成等差数列：

```python
for i in range(5):
    print(i)
```

```text
0
1
2
3
4
```

生成的序列绝不会包括给定的终止值；`range(10)` 生成 10 个值，长度为 10 的序列的所有合法索引。range 可以不从 0 开始，且可以按给定的步长递增（即使是负数步长）：

```pycon
>>> list(range(5, 10))
[5, 6, 7, 8, 9]

>>> list(range(0, 10, 3))
[0, 3, 6, 9]

>>> list(range(-10, -100, -30))
[-10, -40, -70]
```

要按索引迭代序列，可以组合使用 [`range()`](python-11-builtins.zh_CN.md#api-range) 和 [`len()`](python-11-builtins.zh_CN.md#api-len):

```python
a = ['Mary', 'had', 'a', 'little', 'lamb']
for i in range(len(a)):
    print(i, a[i])
```

```text
0 Mary
1 had
2 a
3 little
4 lamb
```

[`range()`](python-11-builtins.zh_CN.md#api-range) 返回的对象在很多方面和列表的行为一样，但其实它和列表不一样。该对象只有在被迭代时才一个一个地返回所期望的列表项，并没有真正生成过一个含有全部项的列表，从而节省了空间。

我们将这样的对象称为可迭代对象，也就是说，适合作为需要获取连续条目直到其变为耗尽状态的函数和构造的目标的对象。 我们已经看到 [`for`](python-07-flow.zh_CN.md#section-2) 语句就是这样的构造，而接受可迭代对象的函数的一个例子是 [`sum()`](python-11-builtins.zh_CN.md#api-sum):

```pycon
>>> sum(range(4))  # 0 + 1 + 2 + 3
6
```

<a id="section-4"></a>

## 4.4. break 和 continue 语句

[`break`](python-06-statements.zh_CN.md#section-7) 语句将跳出最近的一层 [`for`](python-07-flow.zh_CN.md#section-2) 或 `while` 循环：

```python
for n in range(2, 10):
    for x in range(2, n):
        if n % x == 0:
            print(n, 'equals', x, '*', n//x)
            break
```

```text
4 equals 2 * 2
6 equals 2 * 3
8 equals 2 * 4
9 equals 3 * 3
```

`continue` 语句将继续执行循环的下一次迭代：

```python
for num in range(2, 10):
    if num % 2 == 0:
        print('Found an even number', num)
        continue
    print('Found an odd number', num)
```

```text
Found an even number 2
Found an odd number 3
Found an even number 4
Found an odd number 5
Found an even number 6
Found an odd number 7
Found an even number 8
Found an odd number 9
```

<a id="section-5"></a>

## 4.5. 循环的 else 子句

在 `for` 或 `while` 循环中 `break` 语句可能对应一个 `else` 子句。 如果循环在未执行 `break` 的情况下结束，`else` 子句将会执行。

在 [`for`](python-07-flow.zh_CN.md#section-2) 循环中，`else` 子句会在循环结束其最后一次迭代之后，即未执行 break 的情况下被执行。

在 [`while`](python-07-flow.zh_CN.md#section-2) 循环中，它会在循环条件变为假值后执行。

在这两类循环中，当在循环被 [`break`](python-06-statements.zh_CN.md#section-7) 终结时 `else` 子句不会被执行。 当然，其他提前结束循环的方式，如 [`return`](python-06-statements.zh_CN.md#section-6) 或是引发异常，也会跳过 [`else`](python-07-flow.zh_CN.md#section-1) 子句的执行。

下面的搜索质数的 `for` 循环就是一个例子：

```python
for n in range(2, 10):
    for x in range(2, n):
        if n % x == 0:
            print(n, 'equals', x, '*', n//x)
            break
    else:
        print(n, 'is a prime number')
```

```text
2 is a prime number
3 is a prime number
4 equals 2 * 2
5 is a prime number
6 equals 2 * 3
7 is a prime number
8 equals 2 * 4
9 equals 3 * 3
```

（对，这是正确的代码。 仔细看：其中 `else` 子句属于 `for` 循环，而不属于 `if` 语句。）

分析 else 子句的一种方式是想象它对应于循环内的 `if`。 当循环执行时，它将运行一系列的 if/if/if/else。 `if` 位于循环内部，会出现多次。 当出现条件为真的情况时，将发生 `break`。 如果条件一直不为真，则循环外的 `else` 子句将被执行。

当配合循环使用时，`else` 子句更像是 [`try`](python-09-errors.zh_CN.md#section-2) 语句的 `else` 子句而不像 `if` 语句的相应子句：一个 `try` 语句的 `else` 子句会在未发生异常时运行，而一个循环的 `else` 子句会在未发生 `break` 时运行。 有关 `try` 语句和异常的详情，请参阅[异常的处理](python-terrors.zh_CN.md#section-2)。

<a id="section-6"></a>

## 4.6. pass 语句

[`pass`](python-06-statements.zh_CN.md#section-4) 语句不执行任何动作。语法上需要一个语句，但程序毋需执行任何动作时，可以使用该语句。例如：

```python
class MyEmptyClass:
    pass
```

[`pass`](python-06-statements.zh_CN.md#section-4) 还可用作函数或条件语句体的占位符，让你保持在更抽象的层次进行思考。`pass` 会被默默地忽略：

```python
def initlog(*args):
    pass
```
