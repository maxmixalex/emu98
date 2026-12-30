# 语言参考

本参考按程序的结构说明每种语法的含义。阅读代码时，先根据词法规则划分逻辑行和词法单元，再根据表达式和语句的规则确定操作，最后按执行模型解析名称、处理调用与异常。

语法规则中引用的名称链接到相应章节。有关某个对象可用的方法、参数和返回值，参见[库参考](python-library.zh_CN.md)。比较不同解释器时，参见[版本与兼容性](python-versions.zh_CN.md)。

- [1. 引言](python-01-files.zh_CN.md)
  - [1.1. 记法](python-01-files.zh_CN.md#section-1)
  - [1.2. 文件约定](python-01-files.zh_CN.md#section-2)
  - [1.3. 解释器配置](python-01-files.zh_CN.md#section-3)
  - [1.4. 从源码到执行](python-01-files.zh_CN.md#section-4)

- [2. 词法分析](python-02-lexical.zh_CN.md)
  - [2.1. 行结构](python-02-lexical.zh_CN.md#section-1)
  - [2.2. 标识符和关键字](python-02-lexical.zh_CN.md#section-2)
  - [2.3. 字符串和字节串](python-02-lexical.zh_CN.md#section-3)
  - [2.4. 数字字面值](python-02-lexical.zh_CN.md#section-4)
  - [2.5. 运算符和分隔符](python-02-lexical.zh_CN.md#section-5)

- [3. 数据模型](python-03-collections.zh_CN.md)
  - [3.1. 对象、值与类型](python-03-collections.zh_CN.md#section-1)
  - [3.2. 标准类型层次](python-03-collections.zh_CN.md#section-2)
  - [3.3. 容器与引用](python-03-collections.zh_CN.md#section-3)
  - [3.4. 实例与特殊方法](python-03-collections.zh_CN.md#section-4)
  - [3.5. 可哈希对象](python-03-collections.zh_CN.md#section-5)
  - [3.6. 迭代协议](python-03-collections.zh_CN.md#section-6)
  - [3.7. 对象的生存期](python-03-collections.zh_CN.md#section-7)
  - [3.8. 自定义迭代器](python-03-collections.zh_CN.md#section-8)
  - [3.9. 数值运算的操作数次序](python-03-collections.zh_CN.md#section-9)

- [4. 执行模型](python-04-scope.zh_CN.md)
  - [4.1. 代码块](python-04-scope.zh_CN.md#section-1)
  - [4.2. 名称的绑定](python-04-scope.zh_CN.md#section-2)
  - [4.3. 名称的解析](python-04-scope.zh_CN.md#section-3)
  - [4.4. 闭包的生命周期](python-04-scope.zh_CN.md#section-4)
  - [4.5. 自由变量](python-04-scope.zh_CN.md#section-5)
  - [4.6. 异常与栈展开](python-04-scope.zh_CN.md#section-6)
  - [4.7. 动态执行代码](python-04-scope.zh_CN.md#section-7)

- [5. 导入系统](python-10-modules.zh_CN.md)
  - [5.1. import 与 from](python-10-modules.zh_CN.md#section-1)
  - [5.2. 模块的初始化](python-10-modules.zh_CN.md#section-2)
  - [5.3. 两个文件的项目](python-10-modules.zh_CN.md#section-3)
  - [5.4. F5 如何收集依赖](python-10-modules.zh_CN.md#section-4)
  - [5.5. 诊断导入问题](python-10-modules.zh_CN.md#section-5)

- [6. 表达式](python-05-expressions.zh_CN.md)
  - [6.1. 原子与显示式](python-05-expressions.zh_CN.md#section-1)
  - [6.2. 初级表达式](python-05-expressions.zh_CN.md#section-2)
  - [6.3. 算术与移位](python-05-expressions.zh_CN.md#section-3)
  - [6.4. 比较与布尔运算](python-05-expressions.zh_CN.md#section-4)
  - [6.5. 常用运算符，优先级从高到低](python-05-expressions.zh_CN.md#section-5)
  - [6.6. 求值顺序](python-05-expressions.zh_CN.md#section-6)
  - [6.7. 推导式和生成器表达式](python-05-expressions.zh_CN.md#section-7)
  - [6.8. 位运算](python-05-expressions.zh_CN.md#section-8)
  - [6.9. 表达式列表](python-05-expressions.zh_CN.md#section-9)

- [7. 简单语句](python-06-statements.zh_CN.md)
  - [7.1. 赋值目标](python-06-statements.zh_CN.md#section-1)
  - [7.2. 增强赋值](python-06-statements.zh_CN.md#section-2)
  - [7.3. del](python-06-statements.zh_CN.md#section-3)
  - [7.4. pass](python-06-statements.zh_CN.md#section-4)
  - [7.5. assert 语句](python-06-statements.zh_CN.md#section-5)
  - [7.6. return 与 yield 语句](python-06-statements.zh_CN.md#section-6)
  - [7.7. break 与 continue 语句](python-06-statements.zh_CN.md#section-7)
  - [7.8. 其他简单语句](python-06-statements.zh_CN.md#section-8)
  - [7.9. 多重赋值和解包](python-06-statements.zh_CN.md#section-9)
  - [7.10. 表达式语句](python-06-statements.zh_CN.md#section-10)

- [8. 复合语句](python-07-flow.zh_CN.md)
  - [8.1. if、elif 与 else](python-07-flow.zh_CN.md#section-1)
  - [8.2. 迭代和提前结束](python-07-flow.zh_CN.md#section-2)
  - [8.3. 循环的 else 子句](python-07-flow.zh_CN.md#section-3)
  - [8.4. with 语句](python-07-flow.zh_CN.md#section-4)
  - [8.5. 类定义](python-07-flow.zh_CN.md#section-5)
  - [8.6. 类与实例](python-07-flow.zh_CN.md#section-6)

- [8.7. 函数定义与调用](python-08-functions.zh_CN.md)
  - [8.7.1. def](python-08-functions.zh_CN.md#section-1)
  - [8.7.2. 调用与参数绑定](python-08-functions.zh_CN.md#section-2)
  - [8.7.3. return](python-08-functions.zh_CN.md#section-3)
  - [8.7.4. lambda](python-08-functions.zh_CN.md#section-4)
  - [8.7.5. 默认值与可变参数](python-08-functions.zh_CN.md#section-5)
  - [8.7.6. 生成器函数](python-08-functions.zh_CN.md#section-6)
  - [8.7.7. 装饰器](python-08-functions.zh_CN.md#section-7)

- [8.8. 异常](python-09-errors.zh_CN.md)
  - [8.8.1. 引发异常](python-09-errors.zh_CN.md#section-1)
  - [8.8.2. try 语句](python-09-errors.zh_CN.md#section-2)
  - [8.8.3. 异常传播](python-09-errors.zh_CN.md#section-3)
  - [8.8.4. 异常处理器的选择](python-09-errors.zh_CN.md#section-4)
  - [8.8.5. 清理和控制流](python-09-errors.zh_CN.md#section-5)
  - [8.8.6. 阅读异常信息](python-09-errors.zh_CN.md#section-6)

- [9. 顶层组件](python-toplevel.zh_CN.md)
  - [9.1. 完整的程序](python-toplevel.zh_CN.md#section-1)
  - [9.2. 文件输入](python-toplevel.zh_CN.md#section-2)
  - [9.3. 交互式输入](python-toplevel.zh_CN.md#section-3)
  - [9.4. 表达式输入](python-toplevel.zh_CN.md#section-4)

- [10. 语法汇总](python-grammar.zh_CN.md)
  - [10.1. 文件与语句组](python-grammar.zh_CN.md#section-1)
  - [10.2. 简单语句](python-grammar.zh_CN.md#section-2)
  - [10.3. 导入与绑定](python-grammar.zh_CN.md#section-3)
  - [10.4. 复合语句](python-grammar.zh_CN.md#section-4)
  - [10.5. 表达式](python-grammar.zh_CN.md#section-5)
  - [10.6. 从产生式分析表达式](python-grammar.zh_CN.md#section-6)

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
