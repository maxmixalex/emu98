# Python 语言参考手册

本参考手册介绍了本语言的句法与核心语义。在力求简明扼要的同时，也尽量做到准确、完整。

关于内置对象和模块，请参阅 [Python 内置对象参考](python-builtins.zh_CN.md)和 [Python 标准库](python-library.zh_CN.md)。有关本语言的非正式介绍，请参阅 [Python 教程](python-tutorial.zh_CN.md)。

- [1. 引言](python-01-files.zh_CN.md)

- [2. 词法分析](python-02-lexical.zh_CN.md)

- [3. 数据模型](python-03-collections.zh_CN.md)

- [4. 执行模型](python-04-scope.zh_CN.md)

- [5. 导入系统](python-10-modules.zh_CN.md)

- [6. 表达式](python-05-expressions.zh_CN.md)

- [7. 简单语句](python-06-statements.zh_CN.md)

- [8. 复合语句](python-07-flow.zh_CN.md)

- [9. 顶层组件](python-toplevel.zh_CN.md)

- [10. 语法汇总](python-grammar.zh_CN.md)

<a id="section-1"></a>

## 一条语句怎样执行

```python
a = [4, 7]
i = 1
a[i] += 3
print(a)  # [4, 10]
```

词法分析把 `+=` 识别为一个词法单元。语法规则允许 `a[i]` 作为增量赋值的单个目标。求值时先解析 `a` 和 `i`，再读取指定元素。整数加法得到 10，赋值把结果写回原来的位置。其他指向该列表的引用也能看到新值。

相同的语法在不同步骤都可能失败。`i` 未绑定时无法访问下标，下标为 2 时会超出列表范围，若把列表换成元组则最后一步写入失败。这些条件取决于执行时的对象和取值，单靠词法单元序列无法判定。

同一行还牵涉到作用域。若把三条可执行的计算语句放进函数，`a = [4, 7]` 和 `i = 1` 都会建立局部名称。若只把 `a[i] += 3` 放进函数，赋值目标是列表中的位置，函数仍可在模块中查找 `a` 和 `i`。改写成 `a += [3]`，目标就成了名称本身，函数须为 `a` 建立局部绑定或声明它是全局名称。

查阅这类问题时，可沿着语法和语义分别追溯。[增强赋值](python-06-statements.zh_CN.md#section-2)规定目标出现在哪一边、何时求出实参和何时写回。[名称的解析](python-04-scope.zh_CN.md#section-3)规定从哪里取得目标所指的对象。[实例与特殊方法](python-03-collections.zh_CN.md#section-4)则说明为什么换一种对象会改变下标和加法的含义。
