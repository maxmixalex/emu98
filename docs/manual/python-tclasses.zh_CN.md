# 10. 类

类提供了一种方式将数据和功能绑定在一起。 创建新类就是创建一个新的对象*类型*，以允许创建该类型的新*实例*。 每个类的实例可以有一些与其关联的属性用于维持其状态。 类实例还可以有一些方法（由其所属的类来定义）用于修改其状态。

<a id="section-1"></a>

## 10.1. 名称和对象

对象之间相互独立，多个名称（甚至是多个作用域内的多个名称）可以绑定到同一对象。这在其他语言中通常被称为别名。Python 初学者通常不容易理解这个概念，处理数字、字符串、元组等不可变基本类型时，可以不必理会。但是，对于涉及可变对象（如列表、字典，以及大多数其他类型）的 Python 代码的语义，别名可能会产生意料之外的效果。这样做，通常是为了让程序受益，因为别名在某些方面就像指针。例如，传递对象的代价很小，因为实现只传递一个指针；如果函数修改了作为参数传递的对象，调用者就可以看到更改，无需像 Pascal 那样用两个不同的机制来传参。

<a id="section-2"></a>

## 10.2. Python 作用域和命名空间

在介绍类前，首先要介绍 Python 的作用域规则。类定义对命名空间有一些巧妙的技巧，了解作用域和命名空间的工作机制有利于加强对类的理解。并且，即便对于高级 Python 程序员，这方面的知识也很有用。

命名空间是从名称到对象的映射。内置名称的集合、模块中的全局名称、函数调用中的局部名称各自组成一个命名空间。两个模块可以各自定义一个 `maximize` 函数而互不混淆。使用时，在函数名前加上相应的模块名。

点号之后的名称是属性。例如，表达式 `z.real` 中，`real` 是对象 `z` 的属性。严格来说，对模块中名称的引用是属性引用：表达式 `modname.funcname` 中，`modname` 是模块对象，`funcname` 是模块的属性。模块属性和模块中定义的全局名称之间存在直接的映射：它们共享相同的命名空间！

属性可以是只读的或者可写的。 在后一种情况下，可以对属性进行赋值。 模块属性是可写的：你可以写入 `modname.the_answer = 42`。 也可以使用 [`del`](python-06-statements.zh_CN.md#section-3) 语句删除可写属性。 例如，`del modname.the_answer` 将从名为 `modname` 对象中移除属性 `the_answer`。

函数的局部命名空间在函数被调用时被创建，并在函数返回或抛出未在函数内被处理的异常时，被删除。（实际上，用“遗忘”来描述实际发生的情况会更好一些。）当然，每次递归调用都有自己的局部命名空间。

一个命名空间的*作用域*是 Python 代码中的一段文本区域，从这个区域可直接访问该命名空间。“可直接访问”的意思是，该文本区域内的名称在被非限定引用时，查找名称的范围，是包括该命名空间在内的。

作用域虽然是被静态确定的，但会被动态使用。执行期间的任何时刻，都会有 3 或 4 个“命名空间可直接访问”的嵌套作用域：

- 最内层作用域，包含局部名称，并首先在其中进行搜索
- 那些外层闭包函数的作用域，包含“非局部、非全局”的名称，从最靠内层的那个作用域开始，逐层向外搜索。
- 倒数第二层作用域，包含当前模块的全局名称
- 最外层（最后搜索）的作用域，是内置名称的命名空间

如果一个名称被声明为全局，则所有引用和赋值都将直接指向“倒数第二层作用域”，即包含模块的全局名称的作用域。 要重新绑定在最内层作用域以外找到的变量，可以使用 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 语句；如果未使用 nonlocal 声明，这些变量将为只读（尝试写入这样的变量将在最内层作用域中创建一个*新的*局部变量，而使得同名的外部变量保持不变）。

[`global`](python-06-statements.zh_CN.md#section-8) 语句用于表明特定变量在全局作用域里，并应在全局作用域中重新绑定；[`nonlocal`](python-06-statements.zh_CN.md#section-8) 语句表明特定变量在外层作用域中，并应在外层作用域中重新绑定。

<a id="section-3"></a>

## 10.3. 作用域和命名空间示例

下例演示了如何引用不同作用域和名称空间，以及 [`global`](python-06-statements.zh_CN.md#section-8) 和 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 对变量绑定的影响：

```python
def scope_test():
    def do_local():
        spam = "local spam"

    def do_nonlocal():
        nonlocal spam
        spam = "nonlocal spam"

    def do_global():
        global spam
        spam = "global spam"

    spam = "test spam"
    do_local()
    print("After local assignment:", spam)
    do_nonlocal()
    print("After nonlocal assignment:", spam)
    do_global()
    print("After global assignment:", spam)

scope_test()
print("In global scope:", spam)
```

示例代码的输出是：

```text
After local assignment: test spam
After nonlocal assignment: nonlocal spam
After global assignment: nonlocal spam
In global scope: global spam
```

注意，局部赋值（这是默认状态）不会改变 *scope_test* 对 *spam* 的绑定。 [`nonlocal`](python-06-statements.zh_CN.md#section-8) 赋值会改变 *scope_test* 对 *spam* 的绑定，而 [`global`](python-06-statements.zh_CN.md#section-8) 赋值会改变模块层级的绑定。

而且，[`global`](python-06-statements.zh_CN.md#section-8) 赋值前没有 *spam* 的绑定。

<a id="section-4"></a>

## 10.4. 类定义语法

最简单的类定义形式如下：

```python
class ClassName:
    pass
```

与函数定义一样，类定义要先执行才会生效。类定义也可以放在 [`if`](python-07-flow.zh_CN.md#section-1) 语句的分支内或函数中。

当进入类定义时，将创建一个新的命名空间，并将其用作局部作用域，因此，所有对局部变量的赋值都是在这个新命名空间之内。 特别的，函数定义会绑定到这里的新函数名称。

当 (从结尾处) 正常离开类定义时，将创建一个*类对象*。 这基本上是一个围绕类定义所创建的命名空间的包装器；我们将在下一节中了解有关类对象的更多信息。 原始的 (在进入类定义之前有效的) 作用域将重新生效，类对象将在这里与类定义头所给出的类名称进行绑定 (在这个示例中为 `ClassName`)。

<a id="section-5"></a>

## 10.5. 类对象

类对象支持两种操作：属性引用和实例化。

属性引用使用 Python 中所有属性引用所使用的标准语法: `obj.name`。 有效的属性名称是类对象被创建时存在于类命名空间中的所有名称。 因此，如果类定义是这样的：

```python
class MyClass:
    """A simple example class"""
    i = 12345

    def f(self):
        return 'hello world'
```

那么 `MyClass.i` 和 `MyClass.f` 就是有效的属性引用，将分别返回一个整数和一个函数对象。 类属性也可以被赋值，因此可以通过赋值来改变 `MyClass.i` 的值。

类的*实例化*使用函数表示法。 可以把类对象视为是返回该类的一个新实例的不带参数的函数。 举例来说（假设使用上述的类）:

```text
x = MyClass()
```

创建类的新*实例*并将此对象分配给局部变量 `x`。

实例化操作 (“调用”类对象) 会创建一个空对象。 许多类都希望创建的对象实例是根据特定初始状态定制的。 因此一个类可能会定义名为 `__init__()` 的特殊方法，就像这样：

```text
def __init__(self):
    self.data = []
```

当一个类定义了 `__init__()` 方法时，类的实例化会自动为新创建的类实例唤起 `__init__()`。 因此在这个例子中，可以通过以下语句获得一个已初始化的新实例：

```text
x = MyClass()
```

当然，`__init__()` 方法还有一些参数用于实现更高的灵活性。 在这种情况下，提供给类实例化运算符的参数将被传递给 `__init__()`。 例如：

```python
class Complex:
    def __init__(self, realpart, imagpart):
        self.r = realpart
        self.i = imagpart
x = Complex(3.0, -4.5)
print((x.r, x.i))
```

```text
(3.0, -4.5)
```

<a id="section-6"></a>

## 10.6. 实例对象

现在我们能用实例对象做什么？ 实例对象所能理解的唯一操作是属性引用。 有两种有效的属性名称：数据属性和方法。

数据属性相当于 Smalltalk 中的 "实例变量" 和 C++ 中的 "数据成员"。数据属性无需声明；与局部变量一样，它们在首次赋值时就会出现。 例如，如果 `x` 是上面创建的 `MyClass` 的实例，那么下面的代码将打印值 `16` ，而不会留下任何痕迹：

```text
x.counter = 1
while x.counter < 10:
    x.counter = x.counter * 2
print(x.counter)
del x.counter
```

另一种实例属性引用称为*方法*。 方法是“从属于”对象的函数。

实例对象的有效方法名称依赖于其所属的类。 根据定义，一个类中所有是函数对象的属性都是定义了其实例的相应方法。 因此在我们的示例中，`x.f` 是有效的方法引用，因为 `MyClass.f` 是一个函数，而 `x.i` 不是方法，因为 `MyClass.i` 不是函数。 但是 `x.f` 与 `MyClass.f` 并不是一回事，它是一个方法对象，不是函数对象。

<a id="section-7"></a>

## 10.7. 方法对象

通常，方法在绑定后立即被调用：

```pycon
>>> x = MyClass()
>>> x.f()
'hello world'
>>> xf = x.f
>>> xf()
'hello world'
```

当一个方法被调用时究竟会发生什么？ 你可能已经注意到尽管 `f()` 的函数定义指定了一个参数，但上面调用 `x.f()` 时却没有带参数。 这个参数发生了什么事？ 当一个需要参数的函数在不附带任何参数的情况下被调用时 Python 肯定会引发异常，即使参数实际上没有被使用...

实际上，你可能已经猜到了答案：方法的特殊之处就在于实例对象会作为函数的第一个参数被传入。 在我们的示例中，调用 `x.f()` 其实就相当于 `MyClass.f(x)`。 总之，调用一个具有 *n* 个参数的方法就相当于调用再多一个参数的对应函数，这个参数值为方法所属实例对象，位置在其他参数之前。

总而言之，方法的运作方式如下。 当一个实例的非数据属性被引用时，将搜索该实例所属的类。 如果名称表示一个属于函数对象的有效类属性，则指向实例对象和函数对象的引用将被打包为一个方法对象。 当传入一个参数列表调用该方法对象时，将基于实例对象和参数列表构造一个新的参数列表，并传入这个新参数列表调用相应的函数对象。

<a id="section-8"></a>

## 10.8. 类和实例变量

一般来说，实例变量用于每个实例的唯一数据，而类变量用于类的所有实例共享的属性和方法：

```python
class Dog:
    kind = 'canine'

    def __init__(self, name):
        self.name = name
```

```pycon
>>> d = Dog('Fido')
>>> e = Dog('Buddy')
>>> d.kind
'canine'
>>> e.kind
'canine'
>>> d.name
'Fido'
>>> e.name
'Buddy'
```

正如在名称和对象中所讨论的，共享数据可能在涉及可变对象如列表和字典时导致令人惊讶的结果。 例如，以下代码中的 tricks 列表不应被用作类变量因为所有 Dog 实例将共享一个单独的列表：

```python
class Dog:
    tricks = []

    def __init__(self, name):
        self.name = name

    def add_trick(self, trick):
        self.tricks.append(trick)
```

```pycon
>>> d = Dog('Fido')
>>> e = Dog('Buddy')
>>> d.add_trick('roll over')
>>> e.add_trick('play dead')
>>> d.tricks
['roll over', 'play dead']
```

正确的类设计应该使用实例变量：

```python
class Dog:
    def __init__(self, name):
        self.name = name
        self.tricks = []

    def add_trick(self, trick):
        self.tricks.append(trick)
```

```pycon
>>> d = Dog('Fido')
>>> e = Dog('Buddy')
>>> d.add_trick('roll over')
>>> e.add_trick('play dead')
>>> d.tricks
['roll over']
>>> e.tricks
['play dead']
```

如果同样的属性名称同时出现在实例和类中，则属性查找会优先选择实例：

```python
class Warehouse:
   purpose = 'storage'
   region = 'west'
w1 = Warehouse()
print(w1.purpose, w1.region)
w2 = Warehouse()
w2.region = 'east'
print(w2.purpose, w2.region)
```

```text
storage west
storage east
```

<a id="section-9"></a>

## 10.9. 继承

派生类定义的语法如下。

```text
class DerivedClassName(BaseClassName):
    pass
```

派生类定义的执行过程与基类相同。 当构造类对象时，基类会被记住。 此信息将被用来解析属性引用：如果请求的属性在类中找不到，搜索将转往基类中进行查找。 如果基类本身也派生自其他某个类，则此规则将被递归地应用。

派生类的实例化没有任何特殊之处: `DerivedClassName()` 会创建该类的一个新实例。 方法引用将按以下方式解析：搜索相应的类属性，如有必要将按基类继承链逐步向下查找，如果产生了一个函数对象则方法引用就生效。

派生类可能会重写其基类的方法。 因为方法在调用同一对象的其他方法时没有特殊权限，所以基类方法在尝试调用同一基类中定义的另一方法时，可能实际上调用的是该基类的派生类中定义的方法。（对 C++ 程序员的提示：Python 中所有的方法实际上都是 `virtual` 方法。）

```python
class Journey:
    def __init__(self, lengths):
        self.lengths = lengths

    def distance(self):
        return sum(self.lengths)

class ReturnTrip(Journey):
    def distance(self):
        return 2 * super().distance()

road = [7, 5, 3]
for trip in [Journey(road), ReturnTrip(road)]:
    print(trip.distance())
```

`ReturnTrip` 继承了 `Journey` 的初始化方法，重写了 `distance`。循环中的 `trip.distance()` 根据实例所属的类分别返回 `15` 和 `30`。派生类中的 `super().distance()` 将查找继续到基类。在这个位置调用 `self.distance()` 会再次调用当前方法，形成递归。

内置函数 [`isinstance`](python-11-builtins.zh_CN.md#api-isinstance) 判断对象是否为指定类或其派生类的实例，[`issubclass`](python-11-builtins.zh_CN.md#api-issubclass) 判断类之间的继承关系。`isinstance(ReturnTrip(road), Journey)` 和 `issubclass(ReturnTrip, Journey)` 都为真。

<a id="section-10"></a>

## 10.10. 特殊方法

特殊方法使用户定义的类可以参与已有的操作。例如，`len(obj)` 和 `obj[i]` 可以分别由 `__len__` 和 `__getitem__` 实现。下面的类用累计里程表示一条路线，取某一段的长度时才计算相邻读数的差。

```python
class Legs:
    def __init__(self, readings):
        self.readings = readings

    def __len__(self):
        return len(self.readings) - 1

    def __getitem__(self, i):
        if i < 0 or i >= len(self):
            raise IndexError(i)
        return self.readings[i + 1] - self.readings[i]

route = Legs([120, 127, 132, 135])
print(len(route), route[1])
```

`Legs` 要求至少有一个起始读数。四个读数确定三段路程，`route[1]` 返回中间一段的长度 `5`。这个类只接受非负整数索引。负索引和切片需要另行定义。有关特殊方法，参阅[数据模型](python-03-collections.zh_CN.md)。
