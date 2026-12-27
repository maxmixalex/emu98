# 作用域、闭包与对象

## 名称查找与赋值

通常按当前函数、外围函数、模块、内置名称的顺序查找。函数内赋值默认创建局部绑定。读取尚未赋值的局部名称会报错。

| 声明 | 修改对象 |
| --- | --- |
| `global n` | 当前模块的 n |
| `nonlocal n` | 最近的外围函数中已有的 n |

## 闭包的生命周期

外层函数返回后，内层函数仍能访问它捕获的变量。这里 a 和 b 分别保留了两次调用的 n。

```python
def counter(n):
    def step():
        nonlocal n
        n += 1
        return n
    return step

a = counter(4)
b = counter(9)
print(a(), b(), a())  # 5 10 6
```

## 类与实例

`class Name(Base):` 可指定基类。实例方法通过第一个参数接收实例，通常命名为 self。初始化方法 `__init__` 在新实例上设置属性。

```python
class Point:
    def __init__(self, x):
        self.x = x

print(Point(3).x)  # 3
```

## 生成器与 yield

含 yield 的函数在调用时产生迭代器。每次迭代运行到下一条 yield 并保留局部状态，返回或到达函数末尾时迭代结束。

```python
def down(n):
    while n > 0:
        yield n
        n -= 1

print(list(down(3)))  # [3, 2, 1]
```

[目录](python.zh_CN.md)　[‹ 函数与调用](python-06-functions.zh_CN.md)　[模块和依赖 ›](python-08-modules.zh_CN.md)
