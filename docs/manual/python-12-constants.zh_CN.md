# 内置常量

解释器直接识别 `False`、`True` 和 `None`。这些名称区分大小写，不能重新赋值。`false` 和 `none` 可以用作普通标识符，若未提供绑定，读取时引发 `NameError`。

<a id="section-1"></a>

## 逻辑值

<a id="api-False"></a>

`False`

[bool](python-11-builtins.zh_CN.md#api-bool) 类型的假值。给 `False` 赋值是非法的并会引发 `SyntaxError`。比较 `3 < 2`、成员检测 `7 in []` 以及 `not True` 均得到这个对象。转换为整数时得到 0。

<a id="api-True"></a>

`True`

`bool` 类型的真值。给 `True` 赋值是非法的并会引发 `SyntaxError`。转换为整数时得到 1。可直接累加比较结果，统计有多少项符合条件。

```python
values = [1010, 945, 1020, 970]
inside = sum(950 <= x <= 1050 for x in values)
print(inside)             # 3
print(inside == len(values))  # False
```

逻辑运算符 `and` 和 `or` 可以返回其他类型的对象。若要求结果必为逻辑值，使用 `bool`。例如 `[] or 4` 得到整数 4，`bool([] or 4)` 得到 `True`。

<a id="section-2"></a>

## 缺失值

<a id="api-None"></a>

`None`

常用于表示无值的对象，例如未向某个函数传入默认参数时。给 `None` 赋值是非法的并会引发 `SyntaxError`。`None` 是 `NoneType` 类型的唯一实例。函数执行到末尾或执行不带表达式的 `return` 时返回此对象。`None` 的真值为假。用 `is None` 可以区分没有结果和结果为零的情形。

```python
def locate(values, target):
    for i in range(len(values)):
        if values[i] == target:
            return i

for target in (4, 7):
    pos = locate([4, 5], target)
    if pos is None:
        print("missing")
    else:
        print(pos)
```

依次显示 `0` 和 `missing`。如果写成 `if not pos:`，下标 0 也会被当作未找到。`None` 也可作为容器内的普通元素。要区分缺键和已存入的 `None`，可用 `key in d` 或者给 [dict.get](python-12-methods.zh_CN.md#api-dict.get) 提供单独的默认对象。

省略实参和显式传入 `None` 也可以表示不同的请求。例如查找一个键时，调用者可能愿意把 `None` 当作缺键时的返回值，同时希望在没有提供默认值时收到异常。用单独创建的对象来表示“未提供”就能保留两种含义。

```python
missing = object()

def lookup(table, key, fallback=missing):
    if fallback is missing:
        return table[key]
    return table.get(key, fallback)

table = {"zero": 0}
print(lookup(table, "zero", None))  # 0
print(lookup(table, "one", None))   # None
```

若省略第二次调用的第三个实参，程序就会执行下标访问并引发 `KeyError`。`missing` 只与它自己按同一性比较，无须规定一个不能出现在数据中的特殊数值。

<a id="section-3"></a>

## 其他常量

<a id="api-Ellipsis"></a>

`Ellipsis`

与省略号字面值 `...` 相同，常用于表示某些东西被省略的对象。可以给 `Ellipsis` 赋值，但是给 `...` 赋值会引发 `SyntaxError`。`... is Ellipsis` 为真。单独一行省略号是一条表达式语句。在[存根](python-16-types.zh_CN.md#section-4)中，它表示实现位于别处。普通函数体若只有 `...`，调用会直接到达函数末尾，返回 `None`。

<a id="api-__debug__"></a>

`__debug__`

该常量为 `True`，给它赋值会引发 `SyntaxError`。解释器执行 [assert](python-06-statements.zh_CN.md#section-5) 语句时会求出测试表达式的值。

**与桌面 Python 的差异**　计算器未定义 `NotImplemented`。引用该名称会引发 `NameError`。`NotImplementedError` 是可由 `raise` 引发、可由 `except` 捕获的[异常类](python-12-types-exceptions.zh_CN.md#api-NotImplementedError)。
