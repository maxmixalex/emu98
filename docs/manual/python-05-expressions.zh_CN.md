# 6. 表达式

<a id="section-1"></a>

## 6.1. 原子与显示式

原子是最基本的表达式元素。最简单的原子有名称、内置常量和字面值。较复杂的原子以成对的分隔符标明。列表、集合和字典各有构造相应容器的语法，称为显示式。

```text
atom    ::= identifier | literal | "(" [expression_list] ")"
          | list_display | dict_display | set_display
list_display ::= "[" [expression_list | comprehension] "]"
comprehension ::= expression "for" target "in" iterable [comp_iter]
comp_iter ::= "for" target "in" iterable [comp_iter] | "if" expression [comp_iter]
```

名称求值得到它绑定的对象。括号内只有一个表达式且无逗号时，结果就是该表达式的值。非空元组由逗号构成。`{}` 创建空字典，空集合由 `set()` 创建。推导式的各子句按从左到右的顺序嵌套执行。

```python
print((3), (3,))
pairs = [(x, y) for x in range(3) for y in range(x)]
print(pairs)  # [(1, 0), (2, 0), (2, 1)]
```

集合显示式和字典显示式都用花括号界定。空花括号始终创建空字典。

```text
set_display  ::= "{" (expression_list | comprehension) "}"
dict_display ::= "{" [pairs | dict_comp] "}"
pairs        ::= pair ("," pair)* [","]
pair         ::= expression ":" expression
dict_comp    ::= pair comp_for
```

字典显示式中，每一项用冒号分隔键和值。定位到同一个键的多项依次写入，保留最后一个值。集合显示式只保留互不相等的元素。列表保留所有项及其顺序。

```python
values = [2, 3, 2]
print([n*n for n in values])       # [4, 9, 4]
print(sorted({n*n for n in values}))  # [4, 9]
last = {values[i]: i for i in range(len(values))}
print(last[2], last[3])            # 2 1
```

容器显示式中的 `[*seq]` 和 `{**d}` 不可用。用 `list(seq)` 或 `dict(d)` 创建浅副本。要合并多个字典，可在第一个字典的副本上依次调用 [update](python-12-methods.zh_CN.md#api-dict.update)。

<a id="section-2"></a>

## 6.2. 初级表达式

```text
primary      ::= atom | attributeref | subscription | slicing | call
attributeref ::= primary "." identifier
subscription ::= primary "[" expression_list "]"
slicing      ::= primary "[" [lower] ":" [upper] [":" [step]] "]"
call         ::= primary "(" [arguments] ")"
```

初级表达式可以连续出现。求值 `a[i].f(x)` 时先得到 `a[i]`，然后获取属性 `f`，最后以 `x` 的值为实参调用它。序列下标从零开始，负下标从末尾计数。切片不含终止位置。省略步长时默认取 1。零步长引发 `ValueError`。

**实现说明**　列表支持负步长和跨项切片。字符串、字节串和元组使用非单位步长时会引发 `NotImplementedError`。例如，`"abcd"[::-1]` 会失败。下例先构造列表，再对列表进行逆序切片。

```python
a = "abcd"
print(a[1:3], a[-1])  # bc d
letters = list(a)
print("".join(letters[::-1]))  # dcba
```

步长为正时，省略边界表示从开头取到末尾。步长为负时，默认从末项开始，向前取到首项之前的位置。显式给出的负下标先按序列长度换算。因此列表逆序切片时，省略终点与写出终点 `-1` 的含义不同。

```python
s = [10, 20, 30, 40]
print(s[3::-1])    # [40, 30, 20, 10]
print(s[3:-1:-1])  # []
print(s[-8:9:2])   # [10, 30]
```

<a id="section-3"></a>

## 6.3. 算术与移位

`/` 计算真除法。`//` 对商向下取整，`%` 的非零结果与除数同号。整数满足 `x == (x // y) * y + x % y`。向左移 n 位等价于乘以 `2**n`，向右移等价于整除 `2**n`。负移位计数引发 `ValueError`。

除数 `y` 为正时，整数余数满足 `0 <= r < y`，除数为负时满足 `y < r <= 0`。因此 `divmod(7, -3)` 得到 `(-3, -2)`。除数为零时引发 `ZeroDivisionError`。浮点运算 [math.fmod](python-13-math.zh_CN.md#api-math.fmod) 使用另一种符号规则。

**幂与一元运算**　`**` 与左侧操作数的结合比一元负号紧，而右侧可以直接跟带符号的因子。`-2**2` 为 −4，`(-2)**2` 为 4，`2**-2` 为 0.25。连续乘幂从右向左组合。`2**3**2` 等价于 `2**(3**2)`。结合顺序决定表达式的结构，各操作数本身仍从左向右求值。

<a id="section-4"></a>

## 6.4. 比较与布尔运算

所有比较运算的优先级相同，低于任何算术、移位或位运算。比较运算可以任意串联。例如 `x < y <= z` 等价于 `x < y and y <= z`，但 `y` 只求值一次。两种写法中，若 `x < y` 为假，都不会对 `z` 求值。

只比较相邻的两个操作数。`x < y > z` 不规定 `x` 和 `z` 之间的关系。`in` 和 `not in` 检测成员关系。在字典中检测的是键。

逻辑运算 `and`、`or` 返回最后求值的操作数。`not` 总是返回布尔值。条件表达式 `x if test else y` 先求 `test` 的值，然后只求被选中的一项。

```python
print(-7 // 3, -7 % 3)  # -3 2
values = []
print(values and values[0])  # []
print(10 if not values else values[0])  # 10
```

`x or default` 会替换所有假值，包括空串、零和空列表。若只需替换缺失的结果，写成 `default if x is None else x`。连续比较相当于用 `and` 连接两次判断，并把中间操作数的值保存下来。若求中间操作数的值会读取输入或推进迭代器，这一区别就会影响结果。

```python
it = iter([5, 8])
print(0 < next(it) < 10)  # True
print(next(it))           # 8
```

**相等性、顺序与同一性**　数值按值比较，所以 `1 == 1.0` 为真。列表和元组是两种不同类型的序列，即使各项相同，`[1] == (1,)` 仍为假。用 `<` 比较这两个对象会引发 `TypeError`。同类列表按字典序比较，第一对不相等的项决定顺序。若一方是另一方的前缀，较短的一方在前。

集合的 `<` 表示真子集。两个不同的集合可以互不包含，此时 `a < b`、`a == b` 和 `a > b` 同时为假。若要按元素个数排序，使用 `sorted(groups, key=len)`。

`is` 和 `is not` 只比较标识。对两个数值或字符串做内容比较时，使用 `==` 或 `!=`，无需假设解释器是否复用已有对象。

<a id="section-5"></a>

## 6.5. 常用运算符，优先级从高到低

| 写法 | 含义 |
| --- | --- |
| `f(x)`　`a[i]`　`a.x` | 调用、下标、属性 |
| `**` | 乘幂，向右结合 |
| `+x`　`-x`　`~x` | 正、负、按位取反 |
| `*`　`/`　`//`　`%` | 乘、除、向下取整除、余数 |
| `+`　`-` | 加和减 |
| `<<`　`>>` | 左移、右移 |
| 位运算 | 按位与、异或、或，优先级依次降低 |
| `<`　`<=`　`==`　`!=`　`>`　`>=` | 比较，和 in、not in、is、is not 同级 |
| `not`　`and`　`or` | 逻辑运算，优先级依次降低 |
| `x if test else y` | 只计算被选中的分支 |

按位与、异或、或分别写作 `&`、`^`、`|`。

`lambda` 表达式的优先级低于条件表达式。`lambda x: x if x > 0 else 0` 返回一个函数，判断发生在调用时。若要在两个函数中立即选择一个，可以写成 `f if enabled else g`。

<a id="section-6"></a>

## 6.6. 求值顺序

Python 自左向右对表达式求值。赋值语句先求右侧表达式的值，再处理左侧目标。

结合次序决定操作数的分组。幂运算符与其左侧操作数的结合比左侧的一元运算符紧密，与其右侧操作数的结合则不及右侧的一元运算符。`-2**2` 按 `-(2**2)` 求值，结果为 `-4`。`2**-2` 按 `2**(-2)` 求值，结果为 `0.25`。

调用表达式先求被调用对象，再求各实参。例如，`f(g(), h())` 先查找 `f`，再调用 `g` 和 `h`，最后调用 `f`。赋值语句在写入目标之前求右侧表达式的值。参见[赋值目标](python-06-statements.zh_CN.md#section-1)。

下列三个调用按位置从左到右执行。只有当三个操作数都已产生，才开始执行内层乘幂。因而求值次序与右结合规则可同时成立。

```python
seen = []
def term(x):
    seen.append(x)
    return x

answer = term(2) ** term(3) ** term(1)
print(seen)    # [2, 3, 1]
print(answer)  # 8
```

**字典显示式**　各项按书写顺序求值。对单个 `key: value` 项，计算器的解释器先计算值，再计算键。当两个表达式从同一个迭代器中取值时，求值顺序会改变键值的对应关系。

```python
items = iter([1, 2, 3, 4])
d = {next(items): next(items), next(items): next(items)}
print(d[2], d[4])  # 1 3
```

需要按键、值的次序读取时，先写 `key = next(items)` 和 `value = next(items)`，再写 `d[key] = value`。这也明确了只有键而缺少最后一个值时，在哪一步会引发 `StopIteration`。

<a id="section-7"></a>

## 6.7. 推导式和生成器表达式

方括号中的推导式将所有结果收集为列表。用圆括号写成的生成器表达式按请求给出结果。多个 `for` 子句按书写顺序由外到内嵌套，每个 `if` 只筛选在它之前已产生的组合。

```python
pairs = [(x, y) for x in [1, 2] for y in [2, 3] if x < y]
print(pairs)  # [(1, 2), (1, 3), (2, 3)]
squares = (x * x for x in range(4))
print(sum(squares), list(squares))  # 14 []
```

`sum` 消耗整个迭代器。需要再遍历时，重新构造生成器表达式，或在结果数量允许时保存列表。

紧接第一个 `for` 的可迭代表达式只求值一次。其后的每个 `for` 则在先前各层选定了变量值之后求一个新的可迭代对象。因此内层区间的边界可以引用外层变量。把筛选条件从内层挪到外层，还可能减少计算内层区间的次数。

```python
n = 4
pairs = [(i, j) for i in range(n)
         if i % 2 == 0
         for j in range(i)]
print(pairs)  # [(2, 0), (2, 1)]
```

当 `i` 为 0 时通过了筛选，但 `range(0)` 为空，没有一项被加入。`i` 为 1 或 3 时连内层的 `range` 也不会求值。若把 `if` 放在最后，结果相同，筛选条件却要对每一对 `(i, j)` 求值。

<a id="section-8"></a>

## 6.8. 位运算

对整数，`x & mask` 提取掩码中为 1 的位，`x | mask` 把对应位置 1，`x ^ mask` 翻转这些位。按位取反满足 `~x == -x - 1`。若只需要最低八位，取反后还应与 `0xff` 相与。

从第 `k` 位开始、宽度为 `w` 的字段可用 `(value >> k) & ((1 << w) - 1)` 读出。写入前先清空该字段，避免遗留原值中的置位。下面替换一个字节中的第 2 至 4 位，最低位编号为 0。

```python
value = 0xff
mask = 7 << 2
value = (value & ~mask) | (2 << 2)
print(hex(value))         # 0xeb
print((value >> 2) & 7)   # 2
```

<a id="section-9"></a>

## 6.9. 表达式列表

```text
expression_list ::= expression ("," expression)* [","]
```

表达式列表中的各个表达式自左向右求值。在赋值的右侧或 `return` 之后，包含至少一个逗号的表达式列表产生一个元组。元组的长度等于表达式的个数。

调用中的逗号通常分隔实参。`f(1, 2)` 传入两个整数，`f((1, 2))` 传入一个二元组，`f((1,))` 传入一个单项元组。`f(1,)` 中的逗号结束实参列表，传入的仍是整数。

下标中的逗号把多个表达式组成一个键。一个以整数对为键的字典可用这种写法表示稀疏表。列表要求整数或切片下标，二维列表则需要连续两次下标操作。

```python
cells = {(0, 1): 7, (2, 3): 5}
print(cells[0, 1])          # 7
print(cells.get((1, 0), 0))  # 0
rows = [[3, 7], [4, 5]]
print(rows[0][1])           # 7
```

只有一个实参的调用和只有一个元素的元组尤其容易混淆。`return value,` 会把 `value` 包成元组。调用者若写 `item, = f()`，就对返回值做一次解包，要求恰有一项。少写等号前的逗号，`item` 所指的就是整个返回值。
