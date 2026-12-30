# 10. 类

类将数据和操作这些数据的函数组织在一起。定义一个类就创建了一种新的对象类型，可以由它生成多个实例。每个实例可以有自己的属性来维护状态，也可以使用类定义的方法来改变状态。

<a id="section-1"></a>

## 10.1. 类对象和实例对象

执行 `class` 语句时，解释器为类体创建一个新的命名空间。类体执行完毕后，解释器创建类对象并将类名绑定到这个对象。类对象支持属性引用和实例化两种操作。

```python
class Complex:
    def __init__(self, realpart, imagpart):
        self.r = realpart
        self.i = imagpart

x = Complex(3.0, -4.5)
print(x.r, x.i)
```

类的实例化使用函数调用的写法。`Complex(3.0, -4.5)` 创建一个实例。如果类定义了 `__init__` 方法，实例化时就会自动调用它。上例将新实例传给 `self`，其余两个实参分别传给 `realpart` 和 `imagpart`。

实例的数据属性在首次赋值时产生。这里的 `self.r` 和 `self.i` 分别保存实部和虚部。示例类只说明如何初始化属性。实际的复数运算可以直接使用内置的 `complex` 类型。

<a id="section-2"></a>

## 10.2. 方法对象

方法是绑定到对象上的函数。类中的普通函数通过实例访问时，会得到一个方法对象。调用方法时，实例自动作为函数的第一个实参传入。依照惯例，相应的形参命名为 `self`。

```python
class Counter:
    def __init__(self):
        self.value = 0

    def add(self, amount):
        self.value += amount
        return self.value

c = Counter()
print(c.add(3))
print(Counter.add(c, 4))
increment = c.add
print(increment(1))
```

三次调用依次输出 `3`、`7` 和 `8`。`c.add(3)` 和 `Counter.add(c, 3)` 调用同一个函数，实参也相同。方法对象可以保存在变量中，稍后再调用。例如，`increment` 保留了对实例 `c` 和函数 `Counter.add` 的引用。

<a id="section-3"></a>

## 10.3. 类变量和实例变量

一般来说，实例变量用于每个实例独有的数据，类变量用于所有实例共享的属性。下例中的 `kind` 是类变量，`name` 和 `tricks` 是实例变量。

```python
class Dog:
    kind = "canine"

    def __init__(self, name):
        self.name = name
        self.tricks = []

    def add_trick(self, trick):
        self.tricks.append(trick)

d = Dog("Fido")
e = Dog("Buddy")
d.add_trick("roll over")
e.add_trick("play dead")
print(d.kind, d.name, d.tricks)
print(e.kind, e.name, e.tricks)
```

```text
canine Fido ['roll over']
canine Buddy ['play dead']
```

读取 `d.kind` 时，解释器在实例中找不到这个属性，便从类中取得它。如果把 `tricks = []` 写在类体中，省去 `__init__` 中相应的赋值，所有实例就会向同一列表追加元素。这类问题也会出现在[可变的默认值](python-functions.zh_CN.md#section-3)中。

<a id="section-4"></a>

## 10.4. 继承

在类名后面的圆括号内给出基类，就可以定义派生类。派生类继承基类的属性，也可以重写基类的方法。以下两个类用同一组路段长度计算单程和往返距离。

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

内置函数 `isinstance` 判断对象是否为指定类或其派生类的实例，`issubclass` 判断类之间的继承关系。`isinstance(ReturnTrip(road), Journey)` 和 `issubclass(ReturnTrip, Journey)` 都为真。

<a id="section-5"></a>

## 10.5. 特殊方法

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
