# 5. 定义函数

函数定义把一组语句和一个形参列表关联起来。把[第一章中的循环](python-intro.zh_CN.md#section-4)写成函数，就能在调用时指定数列的上限，也可以选择直接输出各项或将它们作为列表返回。

<a id="section-1"></a>

## 5.1. 形参、实参和返回值

定义函数使用关键字 `def`，后跟函数名与括号内的形参列表。函数体从下一行开始，必须缩进。执行定义时，解释器把函数名与函数对象绑定在一起。调用函数时才执行函数体。

```python
def fib(n):
    a, b = 0, 1
    while a < n:
        print(a, end=" ")
        a, b = b, a + b
    print()

fib(100)
```

```text
0 1 1 2 3 5 8 13 21 34 55 89
```

调用 `fib(100)` 时，实参 `100` 绑定到形参 `n`。`n`、`a` 和 `b` 是局部名称，每次调用都使用独立的局部命名空间。关键字实参 `end=" "` 让 `print` 在每个数后面输出一个空格。最后的 `print()` 输出换行符。

`return` 语句结束当前调用并返回一个值。`return` 不带表达式时返回 `None`。函数执行到末尾也返回 `None`，上面的 `fib` 就属于这种情况。要对这些数进行进一步计算，可以改为返回一个列表。

```python
def fib2(n):
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a + b
    return result

terms = fib2(100)
print(terms)
print(sum(terms))
```

`result.append(a)` 调用列表对象 `result` 的方法。函数返回后，调用者用名称 `terms` 引用这个列表。若 `n` 小于或等于 0，循环体不执行，返回值是空列表。

<a id="section-2"></a>

## 5.2. 默认值和关键字实参

为形参指定默认值后，调用函数时可以省略相应的实参。以下函数询问用户是否继续。输入既非肯定也非否定时，函数重复提问，超过重试次数则引发 `ValueError`。

```python
def ask_ok(prompt, retries=4, reminder="Try again"):
    while True:
        reply = input(prompt)
        if reply in ("1", "y", "yes"):
            return True
        if reply in ("0", "n", "no"):
            return False
        retries -= 1
        if retries < 0:
            raise ValueError("invalid reply")
        print(reminder)

if ask_ok("Continue? ", reminder="1=yes, 0=no"):
    print("Continuing")
```

`prompt` 是必选形参。`ask_ok("Continue? ")` 采用两个默认值。`ask_ok("Continue? ", 2)` 按位置指定重试次数。上例通过关键字实参指定 `reminder`，`retries` 仍取默认值 4。位置实参在关键字实参之前。一个形参只能接收一次赋值。

默认值在执行函数定义时求值。因此下例输出 `5`。

```python
i = 5

def f(arg=i):
    print(arg)

i = 6
f()
```

<a id="section-3"></a>

## 5.3. 可变对象作为默认值

默认值只计算一次。当默认值是列表、字典或类的实例等可变对象时，多次调用可能会修改同一对象。下面的函数会累积历次调用传入的值。

```python
def f(a, L=[]):
    L.append(a)
    return L

print(f(1))
print(f(2))
print(f(3))
```

```text
[1]
[1, 2]
[1, 2, 3]
```

如果希望每次省略实参时都建立独立的列表，可以把默认值设为 `None`，在函数体内创建列表。显式传入列表时，`append` 仍然修改传入的对象。

```python
def f(a, L=None):
    if L is None:
        L = []
    L.append(a)
    return L

print(f(1), f(2))
values = [1, 2]
f(3, values)
print(values)
```

<a id="section-4"></a>

## 5.4. 函数对象与 lambda 表达式

函数可以赋给其他名称，也可以作为实参传给另一个函数。内置函数 `sorted` 的 `key` 参数接受一个函数。排序前，`sorted` 用它从每个元素中提取一个比较键。

```python
def temperature(row):
    return row[1]

rows = [("Bay", 19), ("Hill", 11), ("Town", 16)]
print(sorted(rows, key=temperature))
print(sorted(rows, key=lambda row: row[0]))
```

`key=temperature` 传入函数本身，按温度排序。第二次调用时，使用 `lambda` 表达式创建匿名函数，按地名排序。`lambda` 的函数体限于一个表达式。与普通函数一样，它可以引用外层作用域中的名称。

```python
def make_incrementor(n):
    return lambda x: x + n

f = make_incrementor(42)
print(f(0), f(1))
```

返回的函数保留了对 `n` 的绑定，因此两次调用分别返回 `42` 和 `43`。

<a id="section-5"></a>

## 5.5. 收集和解包实参

定义函数时，`*args` 将剩余的位置实参收集到元组中，`**kwargs` 将未匹配的关键字实参收集到字典中。调用函数时，在可迭代对象前加 `*` 可以将其元素解包成独立的位置实参。

```pycon
>>> list(range(3, 6))
[3, 4, 5]
>>> args = [3, 6]
>>> list(range(*args))
[3, 4, 5]
```

```python
def span(first, *rest):
    values = (first,) + rest
    return max(values) - min(values)

print(span(8, 3, 12))
samples = [12, 14, 10, 11]
print(span(*samples))
```

第一次调用中，`rest` 是元组 `(3, 12)`。第二次调用等价于 `span(12, 14, 10, 11)`。把第一个形参单独列出，要求调用者至少提供一个值。字典可以用 `**` 解包成关键字实参。完整的绑定规则见[函数定义与调用](python-08-functions.zh_CN.md)。
