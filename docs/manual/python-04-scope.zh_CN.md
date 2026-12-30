# 4. 执行模型

<a id="section-1"></a>

## 4.1. 代码块

模块、函数体和类体分别是代码块。代码块在执行帧中运行。每次调用函数都会产生一个新帧，即使被调用者与调用者是同一个函数。帧保存局部绑定和恢复调用者所需的执行位置。

`if`、`for`、`while` 或 `try` 后的语句组在外围代码块中执行。组内绑定的名称在执行结束后仍可见。若循环没有收到任何元素，就不会给循环目标赋值。因此空循环会保留此前的绑定。

```python
i = 12
for i in []:
    pass
print(i)  # 12
for i in [3, 7]:
    pass
print(i)  # 7
```

推导式和生成器表达式有自己的迭代变量。在 `i = 12` 之后执行 `a = [i*i for i in range(3)]`，得到 `[0, 1, 4]`，外围的 `i` 仍为 12。改用 `for i in range(3):` 逐项追加到列表，循环结束后外围的 `i` 就是 2。

<a id="section-2"></a>

## 4.2. 名称的绑定

形参、赋值目标、导入语句、函数和类定义都可以绑定名称。函数体中只要存在绑定操作，整个函数中的该名称就被视为局部名称，除非它已由 `global` 或 `nonlocal` 声明。分支在本次调用中是否执行不影响这一判定。

```python
x = 7
def read(flag):
    if flag:
        x = 12
    return x

print(read(True))  # 12
```

调用 `read(False)` 将读取未绑定的局部变量。即使模块已经将 `x` 绑定到 7，也不会再向模块查找。

在 fx-9860GIII OS 3.50 上，`read(False)` 的异常类型为 `NameError`，消息为 `local variable referenced before assignment`。这里条件是一个形参，须到调用时才知道它的值。若直接在定义中把 `if flag:` 改为 `if False:`，该版本的编译器会略去这个常量假分支，其中的赋值不再建立局部名称，函数反而读到全局值 7。

<a id="section-3"></a>

## 4.3. 名称的解析

```text
global_stmt   ::= "global" identifier_list
nonlocal_stmt ::= "nonlocal" identifier_list
```

自由变量从最近的外围函数作用域开始查找。全局名称先查当前模块，再查内置命名空间。`global` 指向模块中的绑定。`nonlocal` 指向最近的外围函数中已有的绑定。类体中的名称不会自动成为方法的自由变量。

函数可以调用全局列表的方法来改变列表内容，此时无须重新绑定列表名。若对名称执行增量赋值，即使对象支持原地加法，也属于名称绑定。需要给全局名赋值时，在函数中首次使用该名称之前用 `global` 声明。

```python
history = []
calls = 0

def remember(x):
    global calls
    history.append(x)
    calls += 1

remember(3)
remember(5)
print(calls, history)  # 2 [3, 5]
```

`calls` 属于定义 `remember` 的模块。在其他模块中导入该函数，另行定义同名的 `calls`，不会改变前一个绑定。`nonlocal` 声明则必须在外围函数中找到对应绑定，模块级变量不符合这一条件。

以下程序中的 `step` 在三个命名空间中各有一个绑定。方法体内不带限定的 `step` 是全局引用。`self.step` 是属性查找，实例没有该属性时才使用类属性。

```python
step = 1
class Scale:
    step = 2
    def settings(self):
        return step, self.step

a = Scale()
b = Scale()
a.step = 3
print(a.settings())  # (1, 3)
print(b.settings())  # (1, 2)
```

在模块中执行 `step = 4` 后，两次调用返回的第一个分量都变成 4。若改为 `Scale.step = 4`，只有 `b` 读取到的第二个分量改变。`a` 仍有独立的实例属性。

<a id="section-4"></a>

## 4.4. 闭包的生命周期

外层函数返回后，内层函数仍能访问它捕获的变量。这里 a 和 b 分别保留了两次调用的 n。

```python
def counter(n):
    def step():
        nonlocal n
        n += 1
        return n
    return step

a = counter(4)
b = counter(9)
print(a(), b(), a())  # 5 10 6
```

同一次调用产生的多个函数还可以共享一个绑定。这里 `read` 和 `add` 都引用外层形参 `total`。只有 `add` 给它赋新值，因而只有这个函数需要 `nonlocal` 声明。

```python
def meter(total):
    def read():
        return total
    def add(value):
        nonlocal total
        total += value
    return read, add

read, add = meter(10)
add(4)
print(read())  # 14
```

`meter` 返回时，`total` 的绑定由两个内层函数共同保留。把 `read` 或 `add` 赋给另一个名称也不会另建计数。再调用一次 `meter` 才会产生另一组独立的函数和计数。

<a id="section-5"></a>

## 4.5. 自由变量

嵌套函数保留自由变量的绑定。外层作用域的后续赋值会改变闭包读到的值。类命名空间不会成为方法的外层函数作用域。使用 `self.name` 读取实例属性。

函数中的循环可创建多个闭包，它们捕获同一个变量。若要为每个函数保留各自的值，在定义时用默认参数求出当次的值。

```python
def build():
    late = []
    saved = []
    for k in range(3):
        late.append(lambda: k)
        saved.append(lambda n=k: n)
    return late, saved

a, b = build()
print([f() for f in a])  # [2, 2, 2]
print([f() for f in b])  # [0, 1, 2]
```

第一组函数在被调用时才读取 `k`，此时循环已结束。第二组函数分别保存了形参 `n` 的默认值。调用时传入实参可以覆盖默认值。若默认值是可变对象，保存的仍是对原对象的引用。

<a id="section-6"></a>

## 4.6. 异常与栈展开

发生异常时，解释器从当前帧开始查找适用的异常处理器。当前帧没有处理器时，异常沿调用链向外传播。离开受保护的语句组时仍执行相应的 `finally` 子句。详细规则见[异常](python-09-errors.zh_CN.md)。

帧在一次调用的执行期间才参与异常处理器的选择。闭包虽然能取得外围函数保存的名称，调用它时，控制仍沿当前的调用链转移。例如一个函数在 `try` 中创建并返回另一个函数，调用者稍后才执行返回的函数。此时创建者的 `try` 已经结束，无法接收这次调用引发的异常。

<a id="section-7"></a>

## 4.7. 动态执行代码

传给 [exec](python-11-builtins.zh_CN.md#api-exec) 的字符串构成独立的代码块。编译外围函数时，编译器无法用这个字符串中的赋值来决定函数内的局部名称。将需要读写的绑定放入显式提供的字典，可以在多次求值之间共享同一组名称。

```python
base = {"scale": 2}
row = {"x": 7}
exec("y = scale * x", base, row)
print(row["y"])                  # 14
row["scale"] = 3
print(eval("scale*x", base, row))  # 21
print(base["scale"])             # 2
```

第一条动态语句从局部字典 `row` 中读到 `x`，从全局字典 `base` 中读到 `scale`，把 `y` 写入 `row`。增加局部的 `scale` 后，第二次查找在局部字典中就能完成。如果只给出一个字典，则两种查找使用同一个命名空间。

代码块中的 `global` 声明只作用于同一次编译的代码。包含动态语句的外层函数不会因此改变名称的绑定规则。关于文件、单条命令和求值表达式接受的输入形式，参见[顶层组件](python-toplevel.zh_CN.md)。

在 fx-9860GIII OS 3.50 的普通函数中，不给 `eval` 传入命名空间时，字符串中的名称无法直接访问当前函数的形参。即使形参和模块全局变量同名，二者也可有不同的值。可将必要的名称作为字典条目明确传入。

```python
level = 3
def levels(level):
    return level, eval("level"), eval("level", {"level": level})

print(levels(8))  # (8, 3, 8)
```

第一个表达式在 `levels` 的帧中求值，第二个表达式在动态代码中查到模块的绑定，第三个表达式读取传入的字典。`locals()` 同样不列出这个帧中的形参，见 [locals](python-11-builtins.zh_CN.md#api-locals)。
