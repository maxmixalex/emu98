# 5. 表达式

<a id="section-1"></a>

## 5.1. 原子与显示式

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

<a id="section-2"></a>

## 5.2. 初级表达式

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

## 5.3. 算术与移位

`/` 计算真除法。`//` 对商向下取整，`%` 的非零结果与除数同号。整数满足 `x == (x // y) * y + x % y`。向左移 n 位等价于乘以 `2**n`，向右移等价于整除 `2**n`。负移位计数引发 `ValueError`。

除数 `y` 为正时，整数余数满足 `0 <= r < y`，除数为负时满足 `y < r <= 0`。因此 `divmod(7, -3)` 得到 `(-3, -2)`。除数为零时引发 `ZeroDivisionError`。浮点运算 [math.fmod](python-13-math.zh_CN.md#api-math.fmod) 使用另一种符号规则。

<a id="section-4"></a>

## 5.4. 比较与布尔运算

比较可以串联。`a < b <= c` 只对 `b` 求值一次，且仅在第一项比较为真时对 `c` 求值。`in` 检查成员关系。用于字典时检查的是键。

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

<a id="section-5"></a>

## 5.5. 常用运算符，优先级从高到低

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

<a id="section-6"></a>

## 5.6. 求值顺序

二元运算符的操作数自左向右求值。优先级决定每个运算符结合哪些操作数。乘方从右向左结合。乘方左侧的一元负号在乘方后应用，因此 `-2**2` 为 `-4`，`2**-2` 为 `0.25`。

调用表达式先求被调用对象，再求各实参。例如，`f(g(), h())` 先查找 `f`，再调用 `g` 和 `h`，最后调用 `f`。赋值语句在写入目标之前求右侧表达式的值。参见[赋值目标](python-06-statements.zh_CN.md#section-1)。

<a id="section-7"></a>

## 5.7. 推导式和生成器表达式

方括号中的推导式将所有结果收集为列表。用圆括号写成的生成器表达式按请求给出结果。多个 `for` 子句按书写顺序由外到内嵌套，每个 `if` 只筛选在它之前已产生的组合。

```python
pairs = [(x, y) for x in [1, 2] for y in [2, 3] if x < y]
print(pairs)  # [(1, 2), (1, 3), (2, 3)]
squares = (x * x for x in range(4))
print(sum(squares), list(squares))  # 14 []
```

`sum` 消耗整个迭代器。需要再遍历时，重新构造生成器表达式，或在结果数量允许时保存列表。

<a id="section-8"></a>

## 5.8. 位运算

对整数，`x & mask` 提取掩码中为 1 的位，`x | mask` 把对应位置 1，`x ^ mask` 翻转这些位。按位取反满足 `~x == -x - 1`。若只需要最低八位，取反后还应与 `0xff` 相与。

从第 `k` 位开始、宽度为 `w` 的字段可用 `(value >> k) & ((1 << w) - 1)` 读出。写入前先清空该字段，避免遗留原值中的置位。下面替换一个字节中的第 2 至 4 位，最低位编号为 0。

```python
value = 0xff
mask = 7 << 2
value = (value & ~mask) | (2 << 2)
print(hex(value))         # 0xeb
print((value >> 2) & 7)   # 2
```
