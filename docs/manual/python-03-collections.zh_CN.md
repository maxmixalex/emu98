# 3. 数据模型与容器

```text
tuple_display ::= "(" [expression "," [expression_list]] ")"
list_display  ::= "[" [expression_list | comprehension] "]"
dict_display  ::= "{" [pair ("," pair)* [","]] "}"
pair          ::= expression ":" expression
slice         ::= [lower] ":" [upper] [":" [step]]
```

## 容器选择

| 形式 | 特性 |
| --- | --- |
| `"abc"` | 不可变字符串。`"a,b".split(",")` 得到两个元素。 |
| `(1,)` | 单元素元组必须带逗号。元组不可变。 |
| `[2, 3]` | 列表可修改。append 添加到末尾，pop 移除并返回元素。 |
| `{"x": 2}` | 字典将唯一的键映射到值。空字典写作 `{}`。 |
| `{2, 3}` | 集合去除重复项。空集合写作 `set()`。 |

## 索引和切片

序列下标从 0 开始，−1 取最后一项。len 返回元素数。`a[start:stop:step]` 包含 start，不含 stop。步长默认为 1，不能为 0。为兼容较早的 MicroPython，优先使用省略步长的切片。

## 共享和浅复制

`b = a` 让两个名字指向同一个列表。`a[:]` 复制外层列表，内部元素仍可共享。字典索引缺失的键会引发 KeyError。get 可提供默认值。

```python
a = [2, 3, 5]
b = a[:]
b.append(7)
rec = {"last": b[-1]}
print(len(a), rec.get("last", 0))  # 3 7
```

## 对象标识与可变性

元组在构造时固定了所含的引用，引用指向的对象仍可能发生改变。重复操作复制的是引用，`[[0] * 3] * 2` 的两行指向同一列表。推导式可构造彼此独立的行。

```python
grid = [[0] * 3 for row in range(2)]
grid[0][1] = 1
print(grid[1][1])  # 0
```

[目录](python.zh_CN.md)　[‹ 词法分析](python-02-lexical.zh_CN.md)　[执行模型与名称绑定 ›](python-04-scope.zh_CN.md)
