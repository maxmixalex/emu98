# 10. 类

到目前为止，程序常常把数据放在列表里，再把列表传给函数。有时几项数据总是一起使用，而且只有少数几种操作对它们有意义。例如里程表既要记住出发时的读数，又要记住当前读数，还要在每一程开始时重新确定起点。把这些数据和相应的操作放在一起，就很适合用类。

<a id="section-1"></a>

## 10.1. 类和实例

`class` 语句建立一个新类型。下面的 `Trip` 描述一个以千米计的里程表。写出 `Trip(120)` 就能取得这个类型的一个对象，称为实例。

```python
class Trip:
    def __init__(self, reading):
        self.start = reading
        self.current = reading

    def add(self, km):
        self.current += km

    def distance(self):
        return self.current - self.start

a = Trip(120)
b = Trip(900)
a.add(7)
a.add(5)
b.add(3)
print(a.distance(), b.distance())
```

`__init__` 是个有特殊用途的方法。创建实例时，解释器把这个实例和调用处的实参交给它。在 `a = Trip(120)` 中，`reading` 是 120，`self` 就是稍后要称为 `a` 的那个对象。给 `self.start` 赋值会在这个对象上建立一个名为 `start` 的属性。

两次创建得到两个实例。它们都能调用 `add`，各自却有自己的 `current`。在 `a` 上加了两次以后，它的当前读数为 132。`b` 上只加过一次，读数为 903。末行显示的是两段行程各自走过的距离，分别为 12 和 3。

<a id="section-2"></a>

## 10.2. 方法怎样取得实例

`Trip.add` 是类中定义的函数。通过实例读取 `a.add` 时，函数和实例结合起来，产生一个绑定方法。调用 `a.add(7)` 与显式调用 `Trip.add(a, 7)` 有相同的效果。这就是为什么定义里写了两个形参，调用时却只给了一个数。`self` 是第一个形参的惯用名字。

方法本身也可以保存在变量中。下面把列表的方法保存起来。在循环中，`put` 始终向同一张列表追加数据，尽管调用处没有再写出列表名。用户定义的方法具有同样的用法。

```python
distances = []
put = distances.append
for d in [7, 5, 3]:
    put(d)
print(distances)
```

<a id="section-3"></a>

## 10.3. 类变量和实例变量

如果所有的里程表都以千米为单位，就可以在类体中写一次 `unit = "km"`。每一程经过的地点则各不相同。将列表的创建放在 `__init__` 里面，每个实例才会得到自己的一张表。

```python
class Route:
    unit = "km"

    def __init__(self, origin):
        self.stops = [origin]

local = Route("Pier")
express = Route("Pier")
local.stops.append("Market")
print(local.unit, local.stops)
print(express.unit, express.stops)
```

读取 `local.unit` 时，实例没有这个属性，于是从类中找到它。若把 `stops = []` 也写在类体中，然后只用 `self.stops.append(origin)` 记录起点，两条路线就会把地点都加进同一张表。类体在建立类时执行一次，这和[可变的默认参数](python-08-functions.zh_CN.md#section-5)很相似。

<a id="section-4"></a>

## 10.4. 继承

有些路线要折返，走过的路程是单程的两倍。可以先定义一个单程的类，再从它派生一个往返的类。派生类只需改写有区别的方法。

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

`ReturnTrip` 继承了 `Journey` 的初始化方法，却提供了自己的 `distance`。同一行 `trip.distance()` 根据对象不同先返回 15，再返回 30。在派生类的方法中，`super().distance()` 让查找继续到基类。若直接写 `self.distance()`，就会一次又一次调用当前这个方法。

<a id="section-5"></a>

## 10.5. 使新类型适用于已有的操作

为对象定义 `__len__` 和 `__getitem__`，程序就可以用 `len(obj)` 和 `obj[i]` 访问它。例如里程表可以只保存各站的累计读数，在取出某一段时再作减法。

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

给 `Legs` 的列表至少要有一个起始读数。本例有四个读数，故有三段路，中间一段长 5。这个类只接受非负整数下标。要实现负下标和切片，还须为它们规定相应的含义。更多关于特殊方法的说明见[数据模型](python-03-collections.zh_CN.md)。
