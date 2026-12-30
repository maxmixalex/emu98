# 减少峰值内存

<a id="section-1"></a>

## 分清存储空间和工作空间

存储闪存保存源文件。解释器还要在运行时分配编译结果、栈帧、容器和字符串。文件能复制到计算器，不能保证其所有中间结果能同时放入内存。检查 `MemoryError` 时应先查找分配失败的位置。

<a id="section-2"></a>

## 按需生成数值

迭代器的输出有两个很常见的使用方式，1) 对每一个元素执行操作，2) 选择一个符合条件的元素子集。比如，给定一个字符串列表，你可能想去掉每个字符串尾部的空白字符，或是选出所有包含给定子串的字符串。

列表推导式和生成器表达式 (简写："listcomp" 和 "genexp") 让这些操作更加简明。

```pycon
>>> line_list = ['  line 1\n', 'line 2  \n', ' \n', '']

>>> # 生成器表达式 -- 返回迭代器
>>> stripped_iter = (line.strip() for line in line_list)

>>> # 列表推导式 -- 返回列表
>>> stripped_list = [line.strip() for line in line_list]
```

你可以加上条件语句 `"if"` 来选取特定的元素:

```pycon
>>> stripped_list = [line.strip() for line in line_list
...                  if line != ""]
```

通过列表推导式，你会获得一个 Python 列表。`stripped_list` 就是一个包含所有结果行的列表，并不是迭代器。 生成器表达式会返回一个迭代器，它在必要的时候计算结果，避免一次性生成所有的值。 这意味着，如果迭代器返回一个无限数据流或者大量的数据，列表推导式就不太好用了。这种情况下生成器表达式会更受青睐。

```python
def sumsq(n):
    return sum(i * i for i in range(n))

print(sumsq(10))  # 285
```

若先创建 `[i*i for i in range(n)]`，求和时仍需保留整个列表。生成器表达式逐项提供结果，所需的列表槽位不再随 `n` 增长。整数本身所占的空间仍随位数变化。需要随机访问时，使用列表或者只保存最近的一段数据。

生成器仍可能通过局部变量保留全部输入。传入 `(x*x for x in values)` 可以省去平方值列表，但 `values` 本身仍占用内存。若改用 `range` 生成输入，或一次读取一项测量值，还可以省去原始列表。

| 表达式 | 除输入之外需要保留的数据 |
| --- | --- |
| `sum(x*x for x in values)` | 迭代器状态、当前项和累加值 |
| `sum([x*x for x in values])` | 全部平方值，直至求和结束 |
| `sorted(values)` | 容纳所有输入项的新列表 |
| `values.sort()` | 复用原列表，改变其中的顺序 |

<a id="section-3"></a>

## 保持固定长度的窗口

```python
def moving(data, width):
    if width <= 0:
        raise ValueError("width")
    buf = [0] * width
    total = 0
    n = 0
    for value in data:
        pos = n % width
        total -= buf[pos]
        buf[pos] = value
        total += value
        n += 1
        if n >= width:
            yield total / width

for avg in moving([1, 4, 7, 10, 13], 3):
    print(avg)
```

输出依次为 4、7、10。`pos` 周期性回到 0。覆盖旧值之前先从总和减掉它。输入长度不足一个窗口时，生成器没有输出。

窗口宽度为 3 时，第四个读数替换第一个，第五个替换第二个。写入位置绕回开头后，缓冲区中的排列顺序就与时间顺序不同。求和与顺序无关。若窗口已经填满，要读取最旧的一项，使用更新后的计数计算 `buf[n % width]`。

| 读数 | 替换后的缓冲区 | 总和 | 输出 |
| --- | --- | --- | --- |
| 1 | `[1, 0, 0]` | 1 | 暂无 |
| 4 | `[1, 4, 0]` | 5 | 暂无 |
| 7 | `[1, 4, 7]` | 12 | 4 |
| 10 | `[10, 4, 7]` | 21 | 7 |
| 13 | `[10, 13, 7]` | 30 | 10 |

输入 `n` 项时，生成器产出 `max(0, n - width + 1)` 项。若用 `list` 收集全部结果，输出占用的空间仍将随输入量增长。在循环内逐项使用结果，才能把窗口占用的工作空间限制在给定宽度内。

<a id="section-4"></a>

## 查找分配高峰

峰值内存取决于哪些对象会同时存活。一个函数先构造大表，算完结果后立即绘图。在它返回之前，局部变量仍可能保留整张表，图形模块和表就会同时占用工作空间。若将制表和计算移到一个只返回结果的函数中，调用者便可在取得结果后再导入绘图模块。

执行 `a = [x*x for x in a]` 时，在构造新列表期间仍有引用指向旧列表。若允许覆盖原序列，可按下标逐项写回。共享该列表的调用者也会看到修改，因此要先检查哪些地方还需要原始值。

```python
a = [2, 3, 4]
for i in range(len(a)):
    a[i] *= a[i]
print(a)  # [4, 9, 16]
```

生成器的局部变量在 `yield` 处同样有效。把大表藏进生成器，再返回它的第一项，并不能释放表，因为下次调用 `next` 时还要接着用它。若每项都能由下标单独计算，就可以只保存下标。

```python
def changes(values):
    it = iter(values)
    try:
        prev = next(it)
    except StopIteration:
        return
    for current in it:
        yield current - prev
        prev = current

for delta in changes(x*x for x in range(6)):
    print(delta)
```

两层生成器配合产生 1、3、5、7、9。内层只保留产生下一个平方数所需的状态，外层只需保留迭代器和相邻两个值。空输入在第一次 `next` 就结束。只有一项时，`prev` 取得了值，循环体却一次也不执行，因而两种情况都没有差分。
