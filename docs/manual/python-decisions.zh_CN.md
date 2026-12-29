# 3. 条件、循环和输入检查

[CASIO Python](python.zh_CN.md) » [Python 教程](python-tutorial.zh_CN.md) » 3. 条件、循环和输入检查  |  [上一页](python-arithmetic.zh_CN.md)  |  [下一页](python-data.zh_CN.md)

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

## 3.3. 练习

把两个程序合并。分别计算输入格式错误和不在范围内的次数。输入 `970`、`x`、`1100`、`1030` 后结束，应得到平均值 1 000，格式错误和越界各一次。
