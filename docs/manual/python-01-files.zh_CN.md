# 1. 引言

本章说明语言参考使用的记法和计算器的文件约定。初次使用 Python，请从 [Python 教程](python-tutorial.zh_CN.md) 开始。

下文给出计算器接受的词法和句法规则，并说明求值、名称绑定与控制流。另请参阅 [Python 内置对象参考](python-builtins.zh_CN.md)和 [Python 标准库](python-library.zh_CN.md)。

<a id="section-1"></a>

## 1.1. 记法

词法分析和语法的描述采用扩展的巴科斯范式。例如：

```text
name ::=    letter (letter | digit | "_")*
letter ::= "a"..."z" | "A"..."Z"
digit ::=  "0"..."9"
```

在这个示例中，第一行是说 `name` 是一个 `letter` 后面跟由零个或多个 `letter`, `digit` 和下划线组成的序列。而 `letter` 则是从 `'a'` 到 `'z'` 以及从 `A` 到 `Z` 的任意单个字符；`digit` 是从 `0` 到 `9` 的任意单个字符。

每条规则以一个名称打头，后面跟 `::=`。右边的定义使用下列语法元素：

- `name`: 一个指向其他规则的名称。

- `TOKEN`: 词法分析器生成的词元，例如 `NEWLINE`、`INDENT` 或 `DEDENT`。

- `"text"`, `'text'`: 单引号或双引号内的文本必须在字面上匹配（不带引号）。

- `e1 e2`: 仅用空格分隔的项表示一个序列。在这里，`e1` 后面必须跟着 `e2`。

- `e1 | e2`: 竖线分隔备选项。

- `e*`: 星号表示前一项重复零次或多次。

- `e+`: 同样，加号表示一次或多次重复。

- `[e]`: 用方括号括起来的短语表示出现零次或一次。换句话说，所包含的短语是可选的。

- `(e)`: 括号用于分组。

以下符号表示法仅在词法定义中使用。

`"a"..."z"`: 由三个点分隔的两个字面值字符表示在给定（包括）ASCII 字符范围内选择任何单个字符。

`<...>`: 尖括号之间的短语给出了匹配符号的非正式描述 (例如，`<any ASCII character except "\">`)，或者在附近文本中定义的缩写 (例如，`<Lu>`)。

单目运算符 (`*`、`+`) 尽可能紧密地绑定；竖线 (`|`) 绑定最松散。

空格只对分隔记号有意义。

标点同时出现在记法和源码中时，要按引号区分两者。`"[" [items] "]"` 中带引号的方括号必须写入程序，中间不带引号的一对表示可以省略 `items`。因此即使列表为空，源码里仍有 `[`、`]` 两个词法单元。`("," identifier)*` 每重复一次，都要同时读入逗号及其后的名称。

**词法和语法定义**

词法分析器对输入源的单个字符进行操作，而解析器（语法分析器）对词法分析生成的词元流进行操作。

两者之间的实际区别在于，在词法定义中，所有空白符都是重要的。词法分析器会丢弃所有未转换为 `INDENT` 或 `NEWLINE` 等记号的空白符。语法定义随后使用这些记号，而不是源字符。

本文档对两种定义样式使用相同的BNF语法。下一章 ([词法分析](python-02-lexical.zh_CN.md)) 中BNF的所有用法都是词法上的定义；后面章节中的用法是语法定义。

**语义限制**　某些结构只允许出现在指定的代码块中。例如 [`break`](python-06-statements.zh_CN.md#section-7) 本身符合简单语句的语法，但不能出现在循环之外。另一些限制必须等到求值时才可判定。`x[0]` 是合法的下标运算，`x` 可以是非空列表、空列表或整数，三种情况分别返回元素、引发 [`IndexError`](python-12-types-exceptions.zh_CN.md#api-IndexError) 或引发 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError)。

<a id="section-2"></a>

## 1.2. 文件约定

一个源文件包含一个模块的代码。存储闪存中的文件名还决定了导入时使用的模块名。下列约定适用于需要在计算器上编辑和导入的文件。

| 项目 | 便于在计算器上编辑的写法 |
| --- | --- |
| 文件名 | 以字母开头，主名不超过 8 个英文字母或数字，后缀 `.py` |
| 位置 | 存储闪存根目录。项目中的模块并排存放。 |
| 文本 | 在 UTF-8 文件中只用 ASCII 字符，缩进使用空格。 |
| 机内编辑 | 单个文件不超过 150 行，每行不超过 127 个字符 |

这些是机内编辑约束。Emu98 能打开更长的源码，实际运行还受解释器可用内存限制。

文件名的各个部分由不同的规则处理。列表中的 `series.py` 是一个存储文件名，语句 `import series` 中的 `series` 是一个标识符，表达式 `series.values` 中的点则引出属性名。把后缀也写入导入语句会请求一个名为 `series.py` 的分级模块。

<a id="section-3"></a>

## 1.3. 解释器配置

名称的可见性取决于它所在的命名空间。内置名称始终可见，模块名称则由导入语句绑定。用 Python 编写的[模块](python-10-modules.zh_CN.md)和内置模块使用相同的导入语法。

| 来源 | 名称 | 引用方式 |
| --- | --- | --- |
| 内置命名空间 | `len`、`min`、`ValueError` | `len(seq)` |
| 数学与随机数模块 | `math`、`random` | `import math` 后使用 `math.sin(x)` |
| 绘图模块 | `casioplot` | `import casioplot as cp` 后使用 `cp.show_screen()` |
| 可选绘图扩展 | `turtle`、`matplotlib.pyplot` | 适用范围见[兼容性](python-versions.zh_CN.md) |

例如，模块级赋值 `len = 4` 会遮蔽同名的内置函数。执行 `import builtins` 后，`builtins.len` 仍引用原函数。`sys`、`os`、`time`、`io`、`json` 和 `typing` 不属于计算器的内置模块。

<a id="section-4"></a>

## 1.4. 从源码到执行

机内打开文件、编译模块和执行模块体是三个独立操作。因行数超限而无法 OPEN 的文件仍可用 RUN 执行。模块中任意一处语法错误都会使模块的第一条语句也无法执行。语法正确的表达式中若有名称未定义，则要等到实际求值时才会报错。

```python
def choose(use_table):
    if use_table:
        return table[0]
    return 0

print(choose(False))
table = [7]
print(choose(True))
```

编译 `choose` 时会记录对全局名 `table` 的引用。第一次调用走不需要该名称的分支，程序输出 `0`。第二次调用之前，赋值语句已绑定 `table`，函数返回 `7`。把赋值移到第二次调用之后会引发 [`NameError`](python-12-types-exceptions.zh_CN.md#api-NameError)。保留赋值位置但把初始值改为 `[]`，则引发 [`IndexError`](python-12-types-exceptions.zh_CN.md#api-IndexError)。两种错误分别发生在同一表达式的名称查找和下标访问阶段。

每个被导入的源码模块也是单独的编译单位。入口文件已经开始运行之后，才可能在导入行遇到另一个文件的语法错误。因此一个模块中的 [`try`](python-09-errors.zh_CN.md#section-2) 可以处理编译另一个模块时产生的 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)。从字符串建立的新代码块也遵守这一规则。参见[表达式输入](python-toplevel.zh_CN.md#section-4)。
