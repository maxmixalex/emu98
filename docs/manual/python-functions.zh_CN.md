# 5. 函数和模块

<a id="section-1"></a>

## 5.1. 给一段计算命名

把筛选和求平均值写成函数。调用者可以选择区间。没有合格样本时返回 `None`，因而有效的平均值 0 也能与无样本区分。

```python
def mean(data, low=950, high=1050):
    total = 0
    count = 0
    for x in data:
        if low <= x <= high:
            total += x
            count += 1
    if count:
        return total / count
    return None

values = [1010, 945, 1020, 970]
print(mean(values))
print(mean(values, high=1000))
print(mean(values, 1, 10))
```

三次调用得到 1 000、970 和 `None`。第二次调用只指定上界，保留下界默认值。每次调用重新创建 `total` 与 `count`。

<a id="section-2"></a>

## 5.2. 导入计算模块

只把 `def` 至 `return None` 保存为 `stats1.py`。把后面的测试移到另一个文件，避免导入时运行测试。下列程序从同一目录导入 `stats1`。

```python
from stats1 import mean
answer = mean([980, 1000, 1020])
if answer is not None:
    print(answer)
```

从文件列表运行调用方。若报告 `ImportError`，检查文件是否并排存放，导入名是否省去了扩展名。若函数输出旧结果，应先退出 SHELL，保存两个文件后重新运行。

`import stats1` 绑定模块对象，调用写成 `stats1.mean(values)`。这种写法标明函数的来源，也允许两个模块导出同名函数。若使用 `from stats1 import mean`，在调用方给 `mean` 赋一个数值就会覆盖导入的引用。随后执行 `mean(values)` 会引发 `TypeError`。

<a id="section-3"></a>

## 5.3. 练习

增加参数 `offset=0`，在检查范围之前给每个读数加上偏移量。保留 `values` 的原始内容。分别用全零读数、没有合格读数和一个合格读数验证。

```python
def mean(data, low=950, high=1050, offset=0):
    total = count = 0
    for raw in data:
        ms = raw + offset
        if low <= ms <= high:
            total += ms
            count += 1
    if count == 0:
        return None
    return total / count

values = [945, 1048]
print(mean(values, offset=5))
print(values)
print(mean([]) is None)
print(mean([0], low=0))
```

加 5 后，945 恰好落到下界，1048 超过上界，因此参与平均的只有 950。若改在最后对均值做校正，选入的就是另一条记录。第二行输出表明原始读数未改动。最后两次调用区分了没有数据和测得零值两种情况。

如果上下界颠倒代表调用错误，可以在函数开头检查 `low > high` 并引发 `ValueError("limits")`。这样调用者就能区分参数写反和合法区间内没有数据两种情形。
