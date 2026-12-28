# 12. 内置类型与方法

## list

下列方法直接修改列表。索引从 0 开始，负数从末尾回数。

| 调用 | 效果与返回值 |
| --- | --- |
| `a.append(x)` | 末尾增加一项，返回 None |
| `a.extend(it)` | 依次追加迭代结果，返回 None |
| `a.insert(i,x)` | 在位置 i 前插入，返回 None |
| `a.pop([i])` | 移除并返回第 i 项，默认最后一项。索引越界引发 IndexError。 |
| `a.remove(x)` | 移除第一个等于 x 的项。找不到时引发 ValueError。 |
| `a.reverse()`　`a.sort()` | 原地反转、升序排序，均返回 None |

```python
a = [3, 1]
a.append([2, 4])
print(a.pop())  # [2, 4]
a.extend([2, 4])
a.sort()
print(a)        # [1, 2, 3, 4]
```

## dict

键必须可哈希。`d[k]` 在键不存在时引发 KeyError。遍历字典时不要增删键。

| 调用 | 缺键行为 |
| --- | --- |
| `d.get(k[, default])` | 返回默认值，未指定则返回 None。字典不变。 |
| `d.setdefault(k, v)` | 存入并返回 v。已有键则返回原值。 |
| `d.pop(k[, default])` | 有默认值时返回它，否则引发 KeyError。已有键则移除并返回原值。 |

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
print(counts["a"])  # 2
```

## str

字符串不可变。返回字符串的方法会产生结果，原字符串保持不变。

| 调用 | 结果 |
| --- | --- |
| `" a ".strip()` | `"a"` |
| `"a,b".split(",")` | `["a", "b"]` |
| `"-".join(["a","b"])` | `"a-b"` |
| `"ab".find("x")` | −1 |
| `"ab".replace("a","c")` | `"cb"` |
| `"ab".upper()`　`"AB".lower()` | `"AB"`　`"ab"` |

`join` 要求每项都是字符串。若列表含数字，先用 [str](python-11-builtins.zh_CN.md) 转换。

[目录](python.zh_CN.md)　[‹ 内置函数](python-11-builtins.zh_CN.md)　[math 与 random 模块 ›](python-13-math.zh_CN.md)
