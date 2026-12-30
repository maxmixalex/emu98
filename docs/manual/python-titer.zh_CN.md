# 11. 迭代器和生成器

字符串、列表、字典和 `range` 看上去差别很大，`for` 却能以同一种方式使用它们。循环只要求对象提供一种逐项取得内容的办法，不必事先知道内容有多少，也不必知道它们存放在哪里。

<a id="section-1"></a>

## 11.1. 迭代器所记住的位置

内置函数 `iter` 可以从列表取得一个迭代器。每次向 `next` 传入这个迭代器，就从当前位置取出一项并前进一步。

```text
>>> stations = ["Pier", "Market", "Park"]
>>> it = iter(stations)
>>> next(it)
'Pier'
>>> list(it)
['Market', 'Park']
>>> list(it)
[]
>>> stations
['Pier', 'Market', 'Park']
```

`list(it)` 的作用是把迭代器中余下的项收集起来。第一次已经取走了 `"Pier"`，因此只剩两项。第二次收集时连这两项也没有了。原列表从未改变，再调用 `iter(stations)` 就取得一个从头开始的迭代器。同一条路线可以有几个行程各不相同的旅客。

耗尽后再调用 `next(it)` 会引发 `StopIteration`。`for` 把这一信号解释为正常结束。若亲自调用 `next` 来取第一项，就要考虑序列一开始便为空的情形。

只需要查看一次输入的第一项时，常会先用 `next` 取得这一项，再把同一个迭代器交给 `for`。若先对列表写 `next(iter(data))`，再写 `for item in data:`，循环取得的是另一个迭代器，第一项就会再次出现。

例如，计算一串数的最大相邻差时，第一项只是前一次读数，第二项到来时才有一对可以相减。采用同一个迭代器便无须从头数到第二项，也无须为剩下的项另建切片。一个这样的程序见[逐项求差](python-memory.zh_CN.md#section-4)。

<a id="section-2"></a>

## 11.2. 用 yield 逐次产生值

第一章的计圈程序每次都要用到当前和上一个读数。求温度的变化量、相邻两站的距离时也要作同样的减法。可以把这种走过一列数据的办法写成生成器函数。

```python
def changes(readings):
    first = True
    for value in readings:
        if not first:
            yield value - previous
        previous = value
        first = False

laps = changes([0, 63, 127, 188])
print(next(laps))
print(list(laps))
```

调用 `changes` 时，函数体还没有执行。返回的生成器本身是一个迭代器。第一次 `next` 让它从头执行，直到 `yield` 交出 63。此刻函数暂停，`previous` 仍是 0，`value` 则是 63。下一次请求才从 `yield` 后面继续，把 63 记作上一次的读数。`list` 最终收到了 64 和 61。

若输入只有一个读数，循环执行一次却没有机会走到 `yield`。这也正是我们想要的结果，一个站点本身构不成一段路。

<a id="section-3"></a>

## 11.3. 生成器表达式

只要把一个简短的变换应用于每一项时，还可用类似列表推导式的写法。把方括号换成圆括号，就得到生成器表达式。

```python
errors = [-3, 1, 0, 2]
squares = (e * e for e in errors)
print(sum(squares))
print(sum(squares))
print(max(abs(e) for e in errors))
```

第一次求和得到 14，第二次只好对空序列求和，得到 0。最后一行新建了一个生成器，最大绝对偏差为 3。生成器表达式是调用中唯一的实参时，可以借用调用本身的圆括号。若要把平方值既用来求和，又用来求最大值，可以把平方值保存在列表中，或者分别创建两个生成器。

<a id="section-4"></a>

## 11.4. 把几个迭代过程连起来

有一张表，时间和温度分别放在两个序列中。用 `zip` 可以同时从每个序列中取一项，直到较短的一个用完。`map` 则把函数应用到依次取得的各项上。

```python
times = [8, 10, 12, 14]
raw = ["12", "16", "19"]
for hour, temp in zip(times, map(int, raw)):
    print(hour, temp)
```

最后一次读数缺失，因此没有 14 时的输出。若一条记录都不许少，应在两列还是列表时比较它们的长度。对于长度事先未知的来源，参见[处理一批数据](python-sample.zh_CN.md)。
