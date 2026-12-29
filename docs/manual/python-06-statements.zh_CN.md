# 6. 简单语句

[CASIO Python](python.zh_CN.md) » [语言参考](python-language.zh_CN.md) » 6. 简单语句  |  [上一页](python-05-expressions.zh_CN.md)  |  [下一页](python-07-flow.zh_CN.md)

简单语句占一个逻辑行。分号可以分隔同一逻辑行中的多条简单语句。表达式语句执行求值，脚本不会自动显示求值结果。

```text
assignment ::= (targets "=")+ expression_list
augmented  ::= target augop expression
del_stmt   ::= "del" targets
assert_stmt ::= "assert" expression ["," expression]
return_stmt ::= "return" [expression_list]
```

## 6.1. 赋值目标

`target = expression`

先求右侧的值，再按从左到右的顺序写入目标。名称绑定对象，属性赋值和下标赋值请求现有对象修改自身。赋值语句不产生可供外层表达式使用的值。

```python
items = [10, 20]
i = 0
i, items[i] = 1, items[0] + 3
print(items)  # [10, 13]
```

先得到 1 和 13。写入 i 后再计算第二个目标的下标，因此改写的是 items[1]。解包时若元素个数与目标不符，会引发 ValueError。

## 6.2. 增强赋值

`target += expression` 只定位目标一次。列表可以原地扩展，别名也能看到结果。整数相加会产生一个新整数。`-=`、`*=`、`//=` 等使用对应的运算。

## 6.3. del

`del name` 移除绑定。`del seq[i]` 删除一个可变序列元素，后面的元素左移。`del mapping[key]` 删除键值对，缺键时引发 KeyError。删除某个名称之后，其他名称仍可引用同一对象。

## 6.4. pass

`pass` 无操作。语法要求语句块时可用它占位。循环中的 pass 会继续执行本轮剩余语句，`continue` 才会跳到下一轮。

## 6.5. assert 语句

`assert test, message` 先求值测试表达式。结果为假时才求值消息表达式，并以该值引发 `AssertionError`。消息可省略。

## 6.6. return 与 yield 语句

`return` 结束当前函数调用并把结果传给调用方。省略表达式时返回 `None`。`yield` 将值交给生成器的调用方，同时挂起执行帧。二者的差异见[生成器](python-08-functions.zh_CN.md)。

## 6.7. break 与 continue 语句

`break` 终止最近的外围循环。`continue` 开始其下一次迭代。这两条语句都不能跨越函数或类定义去控制外层的循环。循环的 `else` 子句见[复合语句](python-07-flow.zh_CN.md)。

## 6.8. 其他简单语句

`raise` 的形式及传播规则见[异常](python-09-errors.zh_CN.md)。`import` 和 `from` 的名称绑定见[导入系统](python-10-modules.zh_CN.md)。`global` 和 `nonlocal` 声明的作用范围见[执行模型](python-04-scope.zh_CN.md)。

## 6.9. 多重赋值和解包

`a = b = []` 只创建一个列表。`a, b = [], []` 创建两个。解包时，目标数量应与右侧提供的值相同。有星号的目标则收集其余值，结果为一个列表。

```python
first, *middle, last = [3, 4, 5, 6]
print(first, middle, last)  # 3 [4, 5] 6
i = 0
a = [10, 20]
i, a[i] = 1, 30
print(a)  # [10, 30]
```

最后一次赋值先把 `i` 改为 1，再计算目标 `a[i]` 的下标。若两个目标互相影响，分成多行可以明确这一顺序。
