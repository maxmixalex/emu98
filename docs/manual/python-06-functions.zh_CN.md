# 函数与调用

## def 与 return

`def name(params):` 将函数绑定到名称。调用时位置参数按顺序填入，关键字参数按名称匹配。同一个形参不能赋值两次。遗漏必需参数或传入未知关键字会触发 TypeError。

```python
def power(x, n=2):
    return x ** n

print(power(5), power(2, n=3))  # 25 8
```

return 返回一个值并结束本次调用。多个逗号分隔的结果组成元组。只写 return 或执行到函数末尾时返回 None。

## 形参形式

| 形式 | 含义 |
| --- | --- |
| `x` | 必传的普通参数 |
| `n=2` | 省略时采用默认值。置于必传的普通参数之后。 |
| `*args` | 将多余的位置参数收集到元组 |
| `**kw` | 将多余的关键字参数收集到字典 |

默认值在定义时求值一次。需要每次新建列表时用 None 作默认值，在函数体内创建列表。部分固件内置函数只接受位置参数。

## lambda

`lambda x: x*x` 创建只含一个表达式的函数。函数可以作为参数传递或返回，见[闭包](python-07-scope.zh_CN.md)。

[目录](python.zh_CN.md)　[‹ 分支、循环与推导式](python-05-flow.zh_CN.md)　[作用域、闭包与对象 ›](python-07-scope.zh_CN.md)
