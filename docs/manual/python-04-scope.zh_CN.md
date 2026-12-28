# 4. 执行模型

[CASIO Python](python.zh_CN.md) » 4. 执行模型　|　[上一页](python-03-collections.zh_CN.md)　|　[下一页](python-05-expressions.zh_CN.md)

## 4.1. 代码块

模块、函数体和类体分别是代码块。代码块在执行帧中运行。每次调用函数都会产生一个新帧，即使被调用者与调用者是同一个函数。帧保存局部绑定和恢复调用者所需的执行位置。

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

## 4.3. 名称的解析

```text
global_stmt   ::= "global" identifier_list
nonlocal_stmt ::= "nonlocal" identifier_list
```

自由变量从最近的外围函数作用域开始查找。全局名称先查当前模块，再查内置命名空间。`global` 指向模块中的绑定。`nonlocal` 指向最近的外围函数中已有的绑定。类体中的名称不会自动成为方法的自由变量。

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

## 4.5. 自由变量

嵌套函数保留自由变量的绑定。外层作用域的后续赋值会改变闭包读到的值。类命名空间不会成为方法的外层函数作用域。使用 `self.name` 读取实例属性。

## 4.6. 异常与栈展开

发生异常时，解释器从当前帧开始查找适用的异常处理器。当前帧没有处理器时，异常沿调用链向外传播。离开受保护的语句组时仍执行相应的 `finally` 子句。详细规则见[异常](python-09-errors.zh_CN.md)。

[CASIO Python](python.zh_CN.md) » 4. 执行模型　|　[上一页](python-03-collections.zh_CN.md)　|　[下一页](python-05-expressions.zh_CN.md)
