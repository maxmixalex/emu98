# 5. 定义函数

我们已经有了一段计算平均值的程序。如果要分别处理上午和下午的读数，大可把那几行抄两遍。不过这样一来，改变平均方法时必须记得改两处。给这段计算起个名字，规定它需要什么、算出什么，就能像使用内置函数一样多次调用它。

<a id="section-1"></a>

## 5.1. 形参、实参和返回值

```python
def mean(data):
    if data:
        return sum(data) / len(data)
    return None

morning = [1010, 945, 1020]
afternoon = [970, 1000]
print(mean(morning))
print(mean(afternoon))
```

`def` 后面是函数名。括号里的 `data` 是形参，代表每次调用时提供的对象。执行定义只是创建函数，执行到 `mean(morning)` 时才把实参 `morning` 所指的列表交给它。函数体中的 `data` 是个局部名称。另一次调用有自己的 `data`，可以指向完全不同的对象。

`return` 结束当前这次调用，它后面的表达式给出调用的值。空列表没有算术平均数，这里约定用 `None` 表示。函数执行到末尾而没有遇到 `return` 时也会返回 `None`。需要区别“没有结果”和“平均值为零”时，用 `if result is not None:`。

<a id="section-2"></a>

## 5.2. 默认值和关键字实参

假如大多数时候只对 950 到 1050 毫秒的读数感兴趣，可以把这个区间写进定义，偶尔再由调用者指定不同的上限或下限。

```python
def mean(data, low=950, high=1050):
    total = count = 0
    for x in data:
        if low <= x <= high:
            total += x
            count += 1
    if count:
        return total / count

values = [1010, 945, 1020, 970]
print(mean(values))
print(mean(values, high=1000))
print(mean(values, 1, 10))
```

第一次调用沿用两个默认值，平均值是 1000 毫秒。第二次按名称给 `high` 传入 1000，保留 `low` 的默认值，因而只有 970 合适。第三次按位置给出两个界限，没有读数落在区间内，函数就执行到了末尾。位置实参写在关键字实参之前，一个形参只能赋值一次。

<a id="section-3"></a>

## 5.3. 修改传入的对象

给形参重新赋值不会替换调用者的变量。但当调用者和函数使用同一个列表时，双方都能看到对列表本身的修改。下面的函数在已收集的读数末尾追加一项，也允许调用者开始一张新表。

```python
def record(value, series=None):
    if series is None:
        series = []
    series.append(value)
    return series

east = record(12)
record(14, east)
west = record(9)
print(east, west)
```

结果为 `[12, 14] [9]`。如果把默认值写成 `series=[]`，解释器只在执行定义时建立一次空列表。以后每次省略 `series` 都会沿用那张表，包括已经存在的读数。这里把建立列表的语句写在函数体中，使每次需要新表时都得到一个独立的对象。

<a id="section-4"></a>

## 5.4. 函数也可以作实参

排序时会遇到这样的问题。记录中既有地点又有温度，程序怎么知道按哪个字段排序？内置函数 `sorted` 接受一个名为 `key` 的参数。它的值是一个函数，负责从一条记录中取出用于比较的部分。

```python
def temperature(row):
    return row[1]

rows = [("Bay", 19), ("Hill", 11), ("Town", 16)]
print(sorted(rows, key=temperature))
print(sorted(rows, key=lambda row: row[0]))
```

`key=temperature` 把函数本身传给 `sorted`。若写成 `temperature(rows[0])`，得到的只是第一项温度。第二次排序用 `lambda` 建立一个只含一个表达式的小函数，按地名排列。这样的函数也服从普通的名称查找规则。计算较复杂或需要在别处使用时，用 `def` 单独写出定义往往更容易阅读。

<a id="section-5"></a>

## 5.5. 传递一组参数

当实参数量随调用而变化时，函数可以用 `*` 收集多出来的位置实参。反过来，调用时写在序列前的 `*` 会将它展开。

```python
def span(first, *rest):
    values = (first,) + rest
    return max(values) - min(values)

print(span(8, 3, 12))
samples = [12, 14, 10, 11]
print(span(*samples))
```

第一次调用时 `rest` 是元组 `(3, 12)`。第二次调用等价于 `span(12, 14, 10, 11)`。把第一个形参单独列出，要求调用者至少提供一个数，这样 `min` 和 `max` 总有可比较的项。更完整的绑定规则见[函数定义与调用](python-08-functions.zh_CN.md)。
