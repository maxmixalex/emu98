# 4. 控制流程

用 `if` 在几组语句中选择一组执行，用 `for` 遍历一个可迭代对象，用 `while` 在条件成立时重复一组语句。三种语句的子句头都以冒号结尾，下一行开始的语句组必须缩进。

<a id="section-1"></a>

## 4.1. if 语句

下面的程序根据输入整数的值选择一个分支。条件按书写顺序求值，遇到第一个真值就执行相应的语句组，其余分支不再求值。

```python
x = int(input("Integer: "))
if x < 0:
    x = 0
    print("Negative changed to zero")
elif x == 0:
    print("Zero")
elif x == 1:
    print("Single")
else:
    print("More")
```

可以有零个或多个 `elif` 部分，`else` 部分也是可选的。关键字 `elif` 是 “else if” 的缩写，用于避免过多的缩进。如果输入负数，第一个分支将 `x` 改为零。若把紧接着的 `elif` 改成独立的 `if`，第二次判断就会使用修改后的值，再输出 `Zero`。

<a id="section-2"></a>

## 4.2. for 语句与 range 函数

Python 的 `for` 语句按元素在序列中的次序，依次取出字符串或列表等序列的每个元素。

```python
words = ["cat", "window", "defenestrate"]
for w in words:
    print(w, len(w))
```

```text
cat 3
window 6
defenestrate 12
```

内置函数 `range()` 用于生成等差数列。生成的序列不包括给定的终止值。`range(10)` 产生 10 个值，恰好是长度为 10 的序列的所有合法非负索引。起始值默认为 0，步长默认为 1。步长也可以是负数。

```pycon
>>> list(range(5, 10))
[5, 6, 7, 8, 9]
>>> list(range(0, 10, 3))
[0, 3, 6, 9]
>>> list(range(-10, -100, -30))
[-10, -40, -70]
```

`range` 对象在迭代时逐项给出所需的值，无须生成包含全部元素的列表。上例使用 `list` 是为了显示序列中的所有值。`for` 和 `sum` 都可以直接使用 `range`。

```pycon
>>> sum(range(4))
6
```

要按索引遍历序列，可以组合使用 `range()` 和 `len()`。遍历列表时若要删除其中的一些元素，通常更容易的做法是遍历它的副本，或者创建一个[新列表](python-data.zh_CN.md#section-2)。

```python
words = ["cat", "window", "defenestrate"]
for i in range(len(words)):
    print(i, words[i])
```

<a id="section-3"></a>

## 4.3. while 语句

`while` 在每次进入循环体之前判断条件。条件第一次求值就为假时，循环体一次也不执行。作为条件，数值零、空字符串和空列表都为假，非零数和非空序列为真。

辗转相除法可以直接用除数作为循环条件。若 `b` 为正，`a % b` 总在 0 到 `b - 1` 之间，因而余数逐次减小，直至为零。

```python
a, b = 252, 105
while b:
    a, b = b, a % b
print(a)
```

每次迭代都保持两个数的最大公约数不变。循环结束时 `b` 为零，`a` 就是最大公约数 `21`。

<a id="section-4"></a>

## 4.4. break、continue 和循环的 else 子句

`break` 语句跳出最近的一层 `for` 或 `while` 循环。`continue` 语句跳过循环体的剩余部分，开始下一次迭代。循环正常结束时执行 `else` 子句。在 `for` 循环中是迭代对象耗尽时，在 `while` 循环中是条件变为假值时。执行 `break` 提前退出循环会跳过 `else` 子句。

```python
for n in range(2, 10):
    for x in range(2, n):
        if n % x == 0:
            print(n, "equals", x, "*", n // x)
            break
    else:
        print(n, "is a prime number")
```

```text
2 is a prime number
3 is a prime number
4 equals 2 * 2
5 is a prime number
6 equals 2 * 3
7 is a prime number
8 equals 2 * 4
9 equals 3 * 3
```

`else` 与内层 `for` 对齐。找到因数后，`break` 终止搜索。内层循环遍历完所有候选值，才报告 `n` 是素数。`n` 为 2 时，`range(2, 2)` 是空序列，直接执行 `else` 子句。

以下程序略去缺失的记录。`continue` 只影响当前这一次迭代。

```python
values = [1010, None, 945, 1020, 970]
total = count = 0
for ms in values:
    if ms is None:
        continue
    total += ms
    count += 1
if count:
    print(total / count)
```

<a id="section-5"></a>

## 4.5. 条件表达式和短路求值

比较可以连写。`950 <= ms < 1050` 表示 `ms` 大于等于 950 且小于 1050，中间的表达式只求值一次。用 `and` 和 `or` 组合条件，用 `not` 取反。这三个运算符的优先级低于比较运算符，其中 `not` 最高，`or` 最低。

布尔运算符 `and` 和 `or` 是短路运算符。参数从左至右求值，一旦可以确定结果，求值就会停止。返回值是最后一个求了值的操作数。

```pycon
>>> ms = None
>>> ms is not None and 950 <= ms < 1050
False
>>> label = ""
>>> label or "untitled"
'untitled'
```

第一条判断在 `ms is not None` 处结束，因而不会将 `None` 与整数进行比较。第二个表达式在 `label` 为空字符串时取备用标题。
