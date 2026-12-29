# 3. 数据模型

[CASIO Python](python.zh_CN.md) » [语言参考](python-language.zh_CN.md) » 3. 数据模型  |  [上一页](python-02-lexical.zh_CN.md)  |  [下一页](python-04-scope.zh_CN.md)

## 3.1. 对象、值与类型

每个对象都有标识、类型和值。标识在对象存活期间不变。`is` 比较两个对象的标识，`==` 比较值。名称只保存绑定，给名称重新赋值不修改原对象。

```python
a = [2]
b = a
c = a[:]
a[0] = 3
print(a is b, a == c)  # True False
```

## 3.2. 标准类型层次

`None` 是没有显式结果的函数的返回值。布尔值为 `True` 和 `False`。整数支持精确的整型运算。浮点数用有限精度表示，复数由实部和虚部组成。

序列按位置索引。字符串、字节串、元组和范围不可变，列表可变。元组不能替换其中的引用，但它可以引用可变对象。映射按键查找值。集合保存互不相等的可哈希对象，不提供按位置索引的操作。

## 3.3. 容器与引用

重复序列时，每个位置引用原对象。用重复运算构造多行列表时，同一行的修改会通过其他引用可见。需要独立的行时，每次迭代都应创建新对象。

```python
a = [[0] * 2] * 3
b = [[0] * 2 for i in range(3)]
a[0][1] = b[0][1] = 5
print(a[2][1], b[2][1])  # 5 0
```

## 3.4. 实例与特殊方法

调用类会创建实例。初始化方法 `__init__` 接受新实例和调用时的实参。通过实例获取在类中定义的普通方法时，实例自动成为第一个实参。`len(x)` 和 `x[i]` 分别通过类型的长度和下标操作实现。

```python
class Row:
    def __init__(self, data):
        self.data = data
    def __len__(self):
        return len(self.data)
    def __getitem__(self, i):
        return self.data[i]

row = Row([4, 9])
print(len(row), row[1])  # 2 9
```

**参见**　[内置类型](python-12-methods.zh_CN.md)列出容器的操作及其返回值。[执行模型](python-04-scope.zh_CN.md)说明名称的作用域。

## 3.5. 可哈希对象

用作字典键或集合元素的对象必须可哈希。在键的存活期间，哈希值必须保持稳定，比较相等的键必须给出相同的哈希值。列表可以原地修改，不能直接作为键。表示一个固定坐标时，可用一对整数构成的元组。

```python
counts = {}
for point in [(1, 2), (1, 3), (1, 2)]:
    counts[point] = counts.get(point, 0) + 1
print(counts[(1, 2)])  # 2
```

## 3.6. 迭代协议

`iter(obj)` 取得一个迭代器。每次 `next(it)` 消耗一个值。迭代器耗尽后，`next` 引发 `StopIteration`。普通列表可以多次提供新的迭代器，共享的迭代器则只有一个当前位置。

```python
values = [4, 5, 6]
it = iter(values)
print(next(it))    # 4
print(list(it))    # [5, 6]
print(list(it))    # []
print(values)      # [4, 5, 6]
```

## 3.7. 对象的生存期

`del x` 删除名称的绑定。若列表、字典、局部变量或闭包仍引用该对象，它就仍可访问。丢失最后一个引用也不保证立即释放对象占用的存储空间。分配失败的处理见[减少峰值内存](python-memory.zh_CN.md)。
