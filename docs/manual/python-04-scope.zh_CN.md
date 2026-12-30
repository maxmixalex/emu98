# 4. 执行模型

<a id="section-1"></a>

## 4.1. 代码块

Python 程序是由代码块构成的。代码块是被作为一个单元来执行的一段 Python 程序文本。以下几个都属于代码块：模块、函数体和类定义。交互式输入的每条命令都是代码块。传递给内置函数 [`eval()`](python-11-builtins.zh_CN.md#api-eval) 和 [`exec()`](python-11-builtins.zh_CN.md#api-exec) 的字符串参数也是代码块。

代码块在*执行帧*中被执行。一个帧会包含某些管理信息（用于调试）并决定代码块执行完成后应前往何处以及如何继续执行。

[`if`](python-07-flow.zh_CN.md#section-1)、[`for`](python-07-flow.zh_CN.md#section-2)、`while` 或 [`try`](python-09-errors.zh_CN.md#section-2) 后的语句组在外围代码块中执行。组内绑定的名称在执行结束后仍可见。若循环没有收到任何元素，就不会给循环目标赋值。因此空循环会保留此前的绑定。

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

*名称*用于指代对象。名称是通过名称绑定操作来引入的。

下面的结构将名字绑定：

- 函数的正式参数，

- 类定义，

- 函数定义，

- 赋值语句中作为目标出现的标识符，

- [`for`](python-07-flow.zh_CN.md#section-2) 循环头中的目标，

- [`with`](python-07-flow.zh_CN.md#section-4) 语句和 [`except`](python-09-errors.zh_CN.md#section-2) 子句中 `as` 之后的名称，

- [`import`](python-10-modules.zh_CN.md#section-1) 语句。

形式为 `from ... import *` 的 `import` 语句绑定所有在导入的模块中定义的名字，除了那些以下划线开头的名字。这种形式只能在模块级别上使用。

[`del`](python-06-statements.zh_CN.md#section-3) 语句的目标也被视作一种绑定（虽然其实际语义为解除名称绑定）。

每条赋值或导入语句均发生于类或函数内部定义的代码块中，或是发生于模块层级（即最高层级的代码块）。

如果某个名称绑定在一个代码块中，则它就是该代码块的局部变量，除非声明为 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 或 [`global`](python-06-statements.zh_CN.md#section-8)。如果某个名称绑定在模块层级，则它就是全局变量。 （模块代码块的变量既是局部变量又是全局变量。）如果某个变量在一个代码块中被使用但不是在其中定义的，则它是[自由变量](python-04-scope.zh_CN.md#section-5)。

如果一个代码块内的任何位置发生名称绑定操作，则代码块内所有对该名称的使用都会被视为对当前代码块的引用。当一个名称在其被绑定前就在代码块内被使用时将会导致错误。这个规则是很微妙的。 Python 缺少声明语法并且允许名称绑定操作发生于代码块内的任何位置。一个代码块的局部变量可通过在整个代码块文本中扫描名称绑定操作来确定。

```python
x = 7
def read(flag):
    if flag:
        x = 12
    return x

print(read(True))  # 12
```

`read(False)` 在局部变量 `x` 绑定之前引用了它，因而引发 [`NameError`](python-12-types-exceptions.zh_CN.md#api-NameError)，消息为 `local variable referenced before assignment`。全局名称 `x` 的绑定不参与此次查找。

<a id="section-3"></a>

## 4.3. 名称的解析

```text
global_stmt   ::= "global" identifier_list
nonlocal_stmt ::= "nonlocal" identifier_list
```

*作用域*定义了一个代码块中名称的可见性。如果代码块中定义了一个局部变量，则其作用域包含该代码块。如果定义发生于函数代码块中，则其作用域会扩展到该函数所包含的任何代码块，除非有某个被包含代码块引入了对该名称的不同绑定。

当一个名称在代码块中被使用时，会由包含它的最近作用域来解析。对一个代码块可见的所有这种作用域的集合称为该代码块的*环境*。

当一个名称完全找不到时，将会引发 [`NameError`](python-12-types-exceptions.zh_CN.md#api-NameError) 异常。

如果 [`global`](python-06-statements.zh_CN.md#section-8) 语句出现在一个代码块中，则所有对该语句所指定名称的使用都是在最高层级命名空间内对该名称绑定的引用。名称在最高层级命名空间内的解析是通过搜索全局命名空间，也就是包含该代码块的模块的命名空间，以及内置命名空间即 `builtins` 模块的命名空间。全局命名空间会先被搜索。如果未在其中找到相应名称，将再搜索内置命名空间。

[`global`](python-06-statements.zh_CN.md#section-8) 语句与同一代码块中名称绑定具有相同的作用域。如果一个自由变量的最近包含作用域中有一条 global 语句，则该自由变量也会被当作是全局变量。

`nonlocal` 语句会使得相应的名称指向之前在最近包含函数作用域中绑定的变量。如果指定的名称不存在于任何包含函数作用域中则将在编译时引发 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)。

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

类定义代码块以及传给 [`exec()`](python-11-builtins.zh_CN.md#api-exec) 和 [`eval()`](python-11-builtins.zh_CN.md#api-eval) 的参数是名称解析的上下文中的特殊情况。类定义是可能使用并定义名称的可执行语句。这些引用遵循正常的名称解析规则，例外之处在于未绑定的局部变量会在全局命名空间中查找。类定义的命名空间会成为该类的属性字典。在类代码块中定义的名称的作用域会被限制在类代码块中；它不会扩展到方法的代码块中。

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

同一次调用产生的多个函数还可以共享一个绑定。这里 `read` 和 `add` 都引用外层形参 `total`。只有 `add` 给它赋新值，因而只有这个函数需要 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 声明。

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

自由变量的名称解析发生于运行时而不是编译时。这意味着以下代码将打印出 42:

```text
i = 10
def f():
    print(i)
i = 42
f()
```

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

异常是中断代码块的正常控制流程以便处理错误或其他异常条件的一种方式。异常会在错误被检测到的位置*引发*，它可以被当前包围代码块或是任何直接或间接唤起发生错误的代码块的其他代码块所*处理*。

Python 解释器会在检测到运行时错误（例如零作为除数）的时候引发异常。 Python 程序也可以通过 [`raise`](python-09-errors.zh_CN.md#section-1) 语句显式地引发异常。异常处理是通过 [`try`](python-09-errors.zh_CN.md#section-2) ... `except` 语句来指定的。该语句的 [`finally`](python-09-errors.zh_CN.md#section-5) 子句可被用来指定清理代码，它并不处理异常，而是无论之前的代码是否发生异常都会被执行。

Python 的错误处理采用的是“终止”模型：异常处理器可以找出发生了什么问题，并在外层继续执行，但它不能修复错误的根源并重试失败的操作（除非通过从顶层重新进入出错的代码片段）。

异常是通过类实例来标识的。 [`except`](python-09-errors.zh_CN.md#section-2) 子句会依据实例的类来选择：它必须引用实例的类或是其所属的非虚基类。实例可通过处理器被接收，并可携带有关异常条件的附加信息。

参见[异常](python-09-errors.zh_CN.md)。

帧在一次调用的执行期间才参与异常处理器的选择。闭包虽然能取得外围函数保存的名称，调用它时，控制仍沿当前的调用链转移。例如一个函数在 `try` 中创建并返回另一个函数，调用者稍后才执行返回的函数。此时创建者的 `try` 已经结束，无法接收这次调用引发的异常。

<a id="section-7"></a>

## 4.7. 动态执行代码

[`eval()`](python-11-builtins.zh_CN.md#api-eval) 和 [`exec()`](python-11-builtins.zh_CN.md#api-exec) 函数没有对完整环境的访问权限来解析名称。自由变量的解析不是在最近包含命名空间中，而是在全局命名空间中。 `exec()` 和 `eval()` 函数有可选参数用来重载全局和局部命名空间。如果只指定一个命名空间，则它会同时作用于两者。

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

代码块中的 [`global`](python-06-statements.zh_CN.md#section-8) 声明只作用于同一次编译的代码。包含动态语句的外层函数不会因此改变名称的绑定规则。关于文件、单条命令和求值表达式接受的输入形式，参见[顶层组件](python-toplevel.zh_CN.md)。

省略命名空间参数时，`eval` 不能直接访问调用函数的形参。必要的绑定可通过字典传入。

```python
level = 3
def levels(level):
    return level, eval("level"), eval("level", {"level": level})

print(levels(8))  # (8, 3, 8)
```

第一个表达式在 `levels` 的帧中求值，第二个表达式在动态代码中查到模块的绑定，第三个表达式读取传入的字典。[`locals()`](python-11-builtins.zh_CN.md#api-locals) 同样不列出这个帧中的形参，见 [locals](python-11-builtins.zh_CN.md#api-locals)。
