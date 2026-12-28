# 8. 函数定义与调用

```text
funcdef     ::= "def" name "(" [parameters] ")" ["->" expression] ":" suite
parameter   ::= name [":" expression] ["=" expression]
call        ::= primary "(" [arguments] ")"
lambda_expr ::= "lambda" [parameters_without_annotations] ":" expression
```

## def

```text
def name(parameters):
    suite
```

执行 def 时创建函数并将它绑定到 name。此时求出默认值，调用时才执行函数体。内层函数可以保留[外层名称的绑定](python-04-scope.zh_CN.md)。

| 形参 | 接收方式 |
| --- | --- |
| `x` | 必须提供一个位置实参或同名关键字实参 |
| `n=2` | 省略时使用定义时保存的值 |
| `*args` | 将剩余位置实参收集为元组 |
| `**kw` | 将剩余关键字实参收集为字典 |

## 调用与参数绑定

```python
def scale(x, factor=2):
    return x * factor

pair = (4, 3)
print(scale(4), scale(factor=3, x=4), scale(*pair))
```

依次输出 `8 12 12`。调用处 `*pair` 展开可迭代对象，`**mapping` 按键提供关键字实参。缺少必需参数、重复绑定或参数过多时引发 TypeError。部分固件内置函数只接受位置实参。

**默认对象**　`def f(items=[]):` 会在各次调用间共享列表。每次需要新列表时用 `items=None`，再在函数体内判断 `if items is None:` 并新建。

## return

`return [expression]`

结束当前调用并把值交给调用者。裸 return 和到达函数末尾都返回 None。逗号分隔的多个结果构成元组。含 yield 的函数遵循[生成器](python-04-scope.zh_CN.md)规则。

```python
def split(n):
    return n // 60, n % 60

minutes, seconds = split(125)
print(minutes, seconds)  # 2 5
```

## lambda

`lambda parameters: expression`

返回匿名函数。函数体只能是一个表达式，调用时求值。`lambda x: x*x` 与定义一个返回 x 平方的单参数函数等价。

## 默认值与可变参数

执行定义时即对默认表达式求值。可变默认值由多次调用共享。`*args` 将多余的位置参数收集为元组，`**kwargs` 将剩余的关键字参数收集为字典。单独的 `*` 后面的参数只能按关键字传递。解释器不接受较新的 `/` 形参分隔符。

```python
def add_item(item, *, items=None):
    if items is None:
        items = []
    items.append(item)
    return items

print(add_item(4))  # [4]
```

[目录](python.zh_CN.md)　[‹ 复合语句](python-07-flow.zh_CN.md)　[异常与控制台输入输出 ›](python-09-errors.zh_CN.md)
