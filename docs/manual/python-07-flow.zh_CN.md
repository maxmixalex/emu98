# 7. 复合语句

```text
suite      ::= simple_stmts | NEWLINE INDENT statement+ DEDENT
if_stmt    ::= "if" test ":" suite ("elif" test ":" suite)* ["else" ":" suite]
while_stmt ::= "while" test ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" iterable ":" suite ["else" ":" suite]
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expression ["as" target]
```

## if、elif 与 else

从 if 开始依次测试，只有第一个真分支执行。elif 可重复，最后的 else 可省略。暂时留空的块可写 pass。

## 迭代和提前结束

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

## 列表推导式

`[expr for x in seq if test]` 为每个符合条件的 x 计算 expr。筛选条件可省略。下例生成 1、9、25。内存不足时改用循环逐个处理。

```python
print([i*i for i in range(6) if i % 2])
```

## with 语句

上下文表达式只求值一次。若指定了目标，则将 `__enter__` 的返回值绑定到该目标。进入成功后，即使因返回或异常离开语句体，解释器也会调用 `__exit__`。退出方法返回真值时，异常被抑制。

[目录](python.zh_CN.md)　[‹ 简单语句](python-06-statements.zh_CN.md)　[函数定义与调用 ›](python-08-functions.zh_CN.md)
