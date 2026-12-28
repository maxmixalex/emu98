# 7. 复合语句

[CASIO Python](python.zh_CN.md) » 7. 复合语句　|　[上一页](python-06-statements.zh_CN.md)　|　[下一页](python-08-functions.zh_CN.md)

复合语句由一个或多个子句组成。同一复合语句的子句头具有相同的缩进量。冒号后的语句组可以是同一行内的简单语句序列，也可以是下一行开始的缩进块。只有缩进块可以再嵌套复合语句。

```text
suite      ::= simple_stmts | NEWLINE INDENT statement+ DEDENT
if_stmt    ::= "if" test ":" suite ("elif" test ":" suite)* ["else" ":" suite]
while_stmt ::= "while" test ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" iterable ":" suite ["else" ":" suite]
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expression ["as" target]
```

## 7.1. if、elif 与 else

从 if 开始依次测试，只有第一个真分支执行。elif 可重复，最后的 else 可省略。暂时留空的块可写 pass。

## 7.2. 迭代和提前结束

| 形式 | 规则 |
| --- | --- |
| `for x in seq:` | 依次取可迭代对象中的元素 |
| `range(stop)` | 从 0 到 stop 前一项 |
| `range(start, stop, step)` | 不含 stop。步长默认为 1，可为负，不能为零。 |
| `while test:` | 每轮前判断，为假则退出 |
| `break`　`continue` | 退出最内层循环、跳到下一轮 |

```python
total = 0
for i in range(1, 11):
    if i % 2 == 0:
        continue
    total += i
print(total)  # 25
```

循环的 else 子句只在正常结束时执行。用 break 退出会跳过该子句。

## 7.3. 循环的 else 子句

当 `while` 的条件为假或 `for` 耗尽迭代器时执行 `else`，即使一次也未进入循环体。通过 `break` 离开时跳过该子句。

```python
n = 17
for d in range(2, n):
    if n % d == 0:
        print(d)
        break
else:
    print("prime")
```

## 7.4. with 语句

上下文表达式只求值一次。若指定了目标，则将 `__enter__` 的返回值绑定到该目标。进入成功后，即使因返回或异常离开语句体，解释器也会调用 `__exit__`。退出方法返回真值时，异常被抑制。

## 7.5. 类定义

```text
classdef ::= "class" identifier ["(" [bases] ")"] ":" suite
```

执行类体时会创建一个新的局部命名空间。类体执行完毕后，以其中的绑定构造类对象，并将类名绑定到这个对象。实例通过类查找共享的方法。

## 4.6. 类与实例

`class Name(Base):` 可指定基类。实例方法通过第一个参数接收实例，通常命名为 self。初始化方法 `__init__` 在新实例上设置属性。

```python
class Point:
    def __init__(self, x):
        self.x = x

print(Point(3).x)  # 3
```

**参见**　[函数定义](python-08-functions.zh_CN.md)、[try 语句](python-09-errors.zh_CN.md)。

[CASIO Python](python.zh_CN.md) » 7. 复合语句　|　[上一页](python-06-statements.zh_CN.md)　|　[下一页](python-08-functions.zh_CN.md)
