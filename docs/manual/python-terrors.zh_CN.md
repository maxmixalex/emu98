# 9. 错误和异常

程序有时根本不能开始执行，有时却在读完好几项数据以后才中止。要了解两者的区别，不妨看看解释器拿到一份文件后要做什么。它先分析源代码，辨认出文件中有哪些语句。等到执行某条语句时，它才知道这一次究竟要用哪些值来运算。

<a id="section-1"></a>

## 9.1. 语法错误

假设把 `if n > 0:` 写成了 `if n > 0`。即使 `n` 是负数，文件也不能运行，因为解释器还没有认出这条 `if` 语句的结构。它报告 `SyntaxError`。发生错误的地方和发现错误的地方有时隔着几行。例如，漏掉一个右括号时，下一行可能被当成了同一条表达式的延续。

缩进也参与语法分析。每个 `else` 要和它所属的语句对齐，函数体的第一行必须比 `def` 向右缩进。要暂时留下空的语句组，可以在里面写入 `pass`。单独一行注释不能充当语句。

<a id="section-2"></a>

## 9.2. 执行中的异常

写成 `int(text)` 在语法上没有问题。若 `text` 为 `"12"`，结果是整数 12。换成 `"1.2"` 就会引发 `ValueError`。解释器沿着调用关系寻找能处理该异常的代码。没有找到时，本次执行中止，SHELL 给出异常的类型和位置。

逐项读数时，可以在输入有误后保留已经读入的各项。这里把可能出错的转换单独放在 `try` 中，后面紧接着写出相应的处理办法。

```python
total = 0
while True:
    text = input("Points? ")
    if not text:
        break
    try:
        score = int(text)
    except ValueError:
        print("Use digits")
        continue
    total += score
print(total)
```

空行在转换前结束循环。若转换失败，赋值没有完成，这时 `score` 可能还保留着前一次的分数。处理器末尾的 `continue` 直接回到下一轮，所以这个分数不会重复累加。`except ValueError` 也不会拦住用 [[key:AC/ON]] 发出的中断。

<a id="section-3"></a>

## 9.3. 引发和处理异常

函数的作者知道什么样的输入没有意义，却未必知道调用者希望如何处理它。把这个决定留给调用者的办法是用 `raise` 引发异常。下面的函数计算一段行程的平均速度，距离以米为单位，时间以秒为单位。

```python
def speed(distance, elapsed):
    if elapsed <= 0:
        raise ValueError("time must be positive")
    return distance / elapsed

for seconds in [80, 0, 64]:
    try:
        v = speed(400, seconds)
    except ValueError as err:
        print(err)
    else:
        print(v, "m/s")
```

引发异常后，`speed` 不会继续执行除法。控制转到调用处的 `except` 子句。`as err` 把本次异常对象交给处理器。若调用正常返回，就执行 `else` 中的输出，发生在这里的异常由更外层的代码处理。尽量缩短 `try` 的范围，有助于分清错误发生在哪一步。

<a id="section-4"></a>

## 9.4. 清理工作

程序常要暂时改变一些状态，用完后再恢复。例如要计算去掉最后一项后的平均数，可以暂时取走那一项。`finally` 里的语句在离开 `try` 时执行，无论是正常返回还是因异常离开。

```python
def prior_mean(values):
    last = values.pop()
    try:
        return sum(values) / len(values)
    finally:
        values.append(last)

scores = [10, 14, 25]
print(prior_mean(scores))
print(scores)
```

返回值 12 在执行 `finally` 之前就已经算好，调用者拿到结果时列表也已恢复。若只有一个分数，除法会引发 `ZeroDivisionError`，仍会把分数放回去。这里没有捕获异常，调用者照常收到它。直接写 `values[:-1]` 可以避免修改列表，但会产生一份切片。
