# 6. 简单语句

```text
assignment ::= (targets "=")+ expression_list
augmented  ::= target augop expression
del_stmt   ::= "del" targets
assert_stmt ::= "assert" expression ["," expression]
return_stmt ::= "return" [expression_list]
```

## 赋值目标

`target = expression`

先求右侧的值，再按从左到右的顺序写入目标。名称绑定对象，属性赋值和下标赋值请求现有对象修改自身。赋值语句不产生可供外层表达式使用的值。

```python
items = [10, 20]
i = 0
i, items[i] = 1, items[0] + 3
print(items)  # [10, 13]
```

先得到 1 和 13。写入 i 后再计算第二个目标的下标，因此改写的是 items[1]。解包时若元素个数与目标不符，会引发 ValueError。

## 增强赋值

`target += expression` 只定位目标一次。列表可以原地扩展，别名也能看到结果。整数相加会产生一个新整数。`-=`、`*=`、`//=` 等使用对应的运算。

## del

`del name` 移除绑定。`del seq[i]` 删除一个可变序列元素，后面的元素左移。`del mapping[key]` 删除键值对，缺键时引发 KeyError。删除某个名称之后，其他名称仍可引用同一对象。

## pass

`pass` 无操作。语法要求语句块时可用它占位。循环中的 pass 会继续执行本轮剩余语句，`continue` 才会跳到下一轮。

## 循环的 else

for 正常耗尽或 while 条件变为假时执行对应的 else。通过 break 退出时跳过 else。即使循环体一次也没有进入，正常结束仍执行 else。

```python
for n in (4, 6, 9):
    if n % 2:
        print(n)
        break
else:
    print("none")
```

找到 9 后跳出，只输出 9。换成空元组则输出 none。参见[条件语句和循环](python-07-flow.zh_CN.md)。

## assert 语句

`assert test, message` 先求值测试表达式。结果为假时才求值消息表达式，并以该值引发 `AssertionError`。消息可省略。

[目录](python.zh_CN.md)　[‹ 表达式](python-05-expressions.zh_CN.md)　[复合语句 ›](python-07-flow.zh_CN.md)
