# 2. 数值和字符串

[CASIO Python](python.zh_CN.md) » [Python 教程](python-tutorial.zh_CN.md) » 2. 数值和字符串  |  [上一页](python-intro.zh_CN.md)  |  [下一页](python-decisions.zh_CN.md)

## 2.1. 测量周期

用秒表记录 12 个周期的总时长，单位为毫秒。把总时长除以周期数得到一个周期的平均时长。真除法 `/` 保留小数部分，向下取整除法 `//` 丢弃这里的正小数部分。

```python
elapsed = 12150
cycles = 12
print(elapsed / cycles)
print(elapsed // cycles, elapsed % cycles)
```

结果分别为 `1012.5` 和 `1012 6`。后者中的 6 是总时长减去 `1012 * 12` 的差值。若要换算为秒，可再除以 `1000`。

## 2.2. 由数值构造标签

引号内的数字是字符。两个字符串用 `+` 拼接。字符串和整数不能直接相加，可以把整数转换成文本，或使用格式字段。

```python
run = 3
label = "run" + str(run)
print(label)
print("{}: {} ms".format(label, 1012.5))
print(label[0], label[1:], len(label))
```

最后一行输出 `r un3 4`。首字符的位置是 0。`[1:]` 从位置 1 取到末尾，返回一个新字符串。`label` 保持原值。

## 2.3. 练习

三个周期用了 3 025 毫秒。先打印以毫秒为单位的整数商和余数，再打印以秒为单位的平均周期。将换算放在整数除法之后，观察会损失多少精度。
