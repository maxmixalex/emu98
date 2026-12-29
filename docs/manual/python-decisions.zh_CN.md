# 3. 条件、循环和输入检查

<a id="section-1"></a>

## 3.1. 筛选数据

只接受 950 至 1 050 毫秒的测量值。两个端点都有效。`for` 按输入顺序取值，`if` 决定是否更新累加器。

```python
total = 0
count = 0
for value in [1010, 945, 1020, 970]:
    if 950 <= value <= 1050:
        total += value
        count += 1
if count:
    print(total / count)
else:
    print("No readings")
```

只有 945 不合格，结果为 1 000。末尾的 `if` 与 `for` 对齐，循环结束后才执行。若所有值均不合格，`count` 为零，程序走 `else` 分支，避免除以零。

每次循环开始时，`count` 和 `total` 分别记录已经检查过的读数中合格项的个数与总和。读数不合格时，两者都不变。如果只把更新计数的语句移出内层代码块，最后就会错误地把合格读数之和除以 4。

| 本次读数 | 比较结果 | 累计个数 | 累计时间（毫秒） |
| --- | --- | --- | --- |
| 1010 | `True` | 1 | 1010 |
| 945 | `False` | 1 | 1010 |
| 1020 | `True` | 2 | 2030 |
| 970 | `True` | 3 | 3000 |

<a id="section-2"></a>

## 3.2. 输入检查

把可能失败的转换放在 `try` 中。预期的失败是字符串格式有误，因此只捕获 `ValueError`。空行在转换前结束循环。

```python
while True:
    text = input("ms? ")
    if text == "":
        break
    try:
        value = int(text)
    except ValueError:
        print("Use digits")
        continue
    if 950 <= value <= 1050:
        print("OK")
    else:
        print("Check")
```

`continue` 跳回循环开头。删去它后，如果本次转换失败，后面的判断可能读到上一次有效的值。还没有成功转换过时，名称 `value` 则根本没有绑定。

在输入框依次输入 `970`、`x`、`1100`，每次按 [[key:EXE]] 提交。第四次不输入字符，直接按 [[key:EXE]]。每次循环开始时，`text` 都会重新绑定。只有转换成功时，`value` 才会改变。

| 输入 | 执行路径 | 屏幕输出 |
| --- | --- | --- |
| `970` | 转换成功，在范围内 | `OK` |
| `x` | 转换失败，处理异常后执行 `continue` | `Use digits` |
| `1100` | 转换成功，超过上限 | `Check` |
| 空行 | 在转换前执行 `break` | 结束 |

若把 `except` 下的 `continue` 改成 `pass`，第二轮会额外输出一次 `OK`。原因是 `int("x")` 在赋值前就引发了异常，`value` 仍然保存上一轮的 970。把 `x` 放到第一次输入时，程序没有上一次读数可以使用，这个错误会更容易发现。

<a id="section-3"></a>

## 3.3. 练习

把两个程序合并。分别计算输入格式错误和不在范围内的次数。输入 `970`、`x`、`1100`、`1030` 后结束，应得到平均值 1 000，格式错误和越界各一次。

```python
total = count = invalid = outside = 0
while True:
    text = input("ms? ")
    if text == "":
        break
    try:
        value = int(text)
    except ValueError:
        invalid += 1
        continue
    if not 950 <= value <= 1050:
        outside += 1
        continue
    total += value
    count += 1
if count:
    print(total / count)
else:
    print("No readings")
print(invalid, outside)
```

每次非空输入只让一个计数器加 1，空行不计数。依次输入 `949`、`950`、`1050` 和 `1051` 来检验两个边界及其相邻值。平均数仍是 1000，末行变为 `0 2`。若只输入 `x` 和一个空行，输出应为 `No readings` 和 `1 0`。

只含空格的字符串与空串不同。若希望空格行也能结束输入，读入字符串后立即调用 `strip()`。在转换成整数前判断空串，数值 0 就仍会按越界读数处理。
