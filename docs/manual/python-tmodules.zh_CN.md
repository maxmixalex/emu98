# 7. 模块

退出解释器后再次进入，原来定义的函数和变量已经不存在。将定义保存在文件中，就能在脚本或解释器的交互式会话中反复使用。Python 也可以把一个较长的程序拆分成几个文件，各文件中的定义由其他程序导入。

<a id="section-1"></a>

## 7.1. 创建模块

模块是包含 Python 定义和语句的文件。文件名由模块名加后缀 `.py` 构成。将[第五章的两个函数](python-functions.zh_CN.md#section-1)保存在同一个文件 `fibo.py` 中。

```python
def fib(n):
    a, b = 0, 1
    while a < n:
        print(a, end=" ")
        a, b = b, a + b
    print()

def fib2(n):
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a + b
    return result
```

在文件所在目录按 [[key:F4]] (SHELL)，用 `import` 导入模块。`import fibo` 把模块名 `fibo` 绑定到当前命名空间。此时可以通过模块名访问其中定义的函数。

```pycon
>>> import fibo
>>> fibo.fib(50)
0 1 1 2 3 5 8 13 21 34
>>> fibo.fib2(100)
[0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89]
>>> fibo.__name__
'fibo'
```

<a id="section-2"></a>

## 7.2. 导入名称

每个模块都有自己的命名空间。定义在模块中的函数将这个命名空间用作全局命名空间。两个模块可以使用相同的全局变量名，引用模块属性时用 `模块名.属性名` 区分。

`from` 子句可以把指定的名称直接导入当前命名空间。这样的语句本身不会绑定模块名 `fibo`。

```pycon
>>> from fibo import fib, fib2
>>> fib(30)
0 1 1 2 3 5 8 13 21
>>> fib2(5)
[0, 1, 1, 2, 3]
```

模块名后使用 `as` 时，直接把 `as` 后的名称与导入的模块绑定。`from` 形式也可以为导入的对象指定别名。

```pycon
>>> import fibo as numbers
>>> from fibo import fib2 as fibonacci
>>> numbers.fib2(20) == fibonacci(20)
True
```

`from fibo import *` 会一次引入多个名称，容易覆盖已有绑定。显式列出需要的名称还便于确定每个函数的来源。

<a id="section-3"></a>

## 7.3. 模块的初始化

模块中既可以包含函数定义，也可以包含可执行语句。首次导入时，解释器按文件中的顺序执行顶层语句，完成模块的初始化。函数体只在相应的函数被调用时执行。

例如，将下面两行单独保存为 `counter.py`。

```python
print("initializing")
count = 0
```

在同一次 SHELL 会话中，重复导入通常取得已经加载的模块。第一次导入后修改的模块属性会保留。

```pycon
>>> import counter
initializing
>>> counter.count += 1
>>> import counter
>>> counter.count
1
```

编辑过模块的源文件后，退出 SHELL 再重新进入，以便重新加载定义。两个模块相互导入时，尚未执行到的定义暂时不可用。公用定义可以移到由两者分别导入的第三个模块。

<a id="section-4"></a>

## 7.4. 模块名和文件名

导入语句中的模块名省去 `.py`，并且必须是合法的标识符。例如，`fibo.py` 可以用 `import fibo` 导入。文件名以数字开头、包含连字符或空格时，不能直接写成这样的导入语句。避免使用 `math`、`random` 等内置模块名作为文件名。

下面的入口程序应和 `fibo.py` 放在同一目录。运行这个文件就会调用模块中的函数，单独运行 `fibo.py` 只建立函数定义。

```python
from fibo import fib2

terms = fib2(100)
print(len(terms))
print(sum(terms))
```

有关计算器运行文件时如何设置 `__name__`，参阅[程序入口](python-tportable.zh_CN.md#section-3)。
