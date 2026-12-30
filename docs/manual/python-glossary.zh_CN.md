# 术语对照表

<a id="section-1"></a>

## A - C

**argument（实参）**　在调用函数时传给函数（或方法）的值。可以按位置传入，也可以写成 `name=value` 的形式传入关键字参数。 参见[函数定义与调用](python-08-functions.zh_CN.md#section-2)。

**attribute（属性）**　关联到一个对象的值，通常使用点号表达式按名称来引用。举例来说，如果对象 *o* 具有属性 *a* 则可以用 *o.a* 来引用它。

**bytecode（字节码）**　Python 源代码会被编译为字节码，即 CPython 解释器中表示 Python 程序的内部代码。

**callable（可调用对象）**　可以执行调用运算的对象。调用可附带一组参数，例如 `f(x, y)`。

**class（类）**　用来创建用户定义对象的模板。类定义通常包含对该类的实例进行操作的方法定义。

**class variable（类变量）**　在类中定义的变量，并且仅限在类的层级上修改 (而不是在类的实例中修改)。

**closure variable（闭包变量）**　引用自嵌套作用域的自由变量，它是在外层作用域中定义而不是在运行时自全局或内置命名空间中取得。

**complex number（复数）**　对普通实数系统的扩展，其中所有数字都被表示为一个实部和一个虚部的和。

**CPython**　Python 编程语言的规范实现，在 python.org 上发布。

<a id="section-2"></a>

## D - F

**decorator（装饰器）**　返回值为另一个函数的函数，通常使用 `@wrapper` 语法来应用函数变换。 参见[函数定义与调用](python-08-functions.zh_CN.md#section-7)。

**dictionary（字典）**　一个关联数组，其中的任意键都映射到相应的值。键可以是任何具有 `__hash__()` 和 `__eq__()` 方法的对象。

**dictionary comprehension（字典推导式）**　处理一个可迭代对象中的所有或部分元素并返回结果字典的一种紧凑写法。

**dictionary view（字典视图）**　从 [`dict.keys()`](python-12-methods.zh_CN.md#api-dict.keys), [`dict.values()`](python-12-methods.zh_CN.md#api-dict.values) 和 [`dict.items()`](python-12-methods.zh_CN.md#api-dict.items) 返回的对象被称为字典视图。

**docstring（文档字符串）**　作为类、函数或模块之内的第一个表达式出现的字符串字面值。

**duck-typing（鸭子类型）**　一种编程风格，直接调用或使用对象的方法或属性，无须先查看对象的类型来判断它是否具有正确的接口。

**exhausted（耗尽）**　已产生出全部值的迭代器将处于 *耗尽* 状态。

**expression（表达式）**　一个可以被求值的语法单元。

**extension module（扩展模块）**　以 C 或 C++ 编写的模块，使用 Python 的 C API 来与语言核心以及用户代码进行交互。

**file object（文件对象）**　对外公开面向文件的 API（带有 `read()` 或 `write()` 等方法）以使用下层资源的对象。

**floor division（向下取整除法）**　向下舍入到最接近的整数的数学除法。

**free variable（自由变量）**　自由变量是指在某个命名空间中被使用，但不属于该命名空间中局部变量的任何变量。 参见[执行模型](python-04-scope.zh_CN.md)。

**function（函数）**　可以向调用者返回某个值的一组语句。还可以向其传入零个或多个参数并在函数体执行中被使用。

<a id="section-3"></a>

## G - I

**garbage collection（垃圾回收）**　释放不再被使用的内存空间的过程。

**generator（生成器）**　用于非正式地指代生成器函数或生成器迭代器，取决于具体上下文。

**generator expression（生成器表达式）**　返回一个迭代器的表达式。

**generator function（生成器函数）**　返回生成器迭代器的函数。它和普通函数的区别在于包含 `yield` 表达式，可以在 `for` 循环中依次产生一系列值，也可以用 [`next()`](python-11-builtins.zh_CN.md#api-next) 逐个取得这些值。 参见[函数定义与调用](python-08-functions.zh_CN.md#section-6)。

**generator iterator（生成器迭代器）**　由生成器函数或生成器表达式创建的迭代器。

**hashable（可哈希）**　一个对象如果具有在其生命期内绝不改变的哈希值（它需要有 `__hash__()` 方法），并可以同其他对象进行比较（它需要有 `__eq__()` 方法）就被称为 *可哈希* 对象。

**immutable（不可变对象）**　具有固定值的对象。不可变对象包括数字、字符串和元组。

**interactive（交互）**　Python 带有一个交互式解释器，这意味着你可以在解释器提示符后输入语句和表达式，立即执行并查看其结果。

**interpreted（解释型）**　Python 是一种解释型语言，与之相对的是编译型语言，虽然两者的区别由于字节码编译器的存在而会有所模糊。

**iterable（可迭代对象）**　一种能够逐个返回其成员项的对象。

**iterator（迭代器）**　用于代表一个数据流的对象。将它反复传给内置函数 [`next()`](python-11-builtins.zh_CN.md#api-next) 会逐个返回数据流中的项。没有更多数据时会引发 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration)。 参见[函数式编程指南](python-functional.zh_CN.md#section-5)。

<a id="section-4"></a>

## K - M

**key function（键函数）**　键函数或称整理函数，是能够返回用于排序或排位的值的可调用对象。 参见[排序技巧](python-sorting.zh_CN.md#section-2)。

**lambda**　由一个单独表达式构成的匿名内联函数，表达式会在调用时被求值。 参见[函数定义与调用](python-08-functions.zh_CN.md#section-4)。

**lexical analyzer（词法分析器）**　*分词器*的正式名称。参见词元。

**list（列表）**　一种 Python 内置序列。

**list comprehension（列表推导式）**　处理一个序列中的所有或部分元素并返回结果列表的一种紧凑写法。

**mapping（映射）**　一种支持按键查找的容器对象。内置的 [`dict`](python-11-builtins.zh_CN.md#api-dict) 类型是一种映射。

**method（方法）**　在类内部定义的函数。如果作为该类的实例的一个属性来调用，方法将会获取实例对象作为其第一个参数 (通常命名为 `self`)。 参见[类](python-tclasses.zh_CN.md)。

**module（模块）**　此对象是 Python 代码的一种组织单位。各模块具有独立的命名空间，可包含任意 Python 对象。

**mutable（可变对象）**　一种带有在程序运行期间允许修改的状态的对象。

<a id="section-5"></a>

## N - R

**namespace（命名空间）**　命名空间是存放变量的场所。

**nested scope（嵌套作用域）**　引用外层定义中的变量的能力。

**object（对象）**　任何具有状态（属性或值）以及预定义行为（方法）的数据。

**parameter（形参）**　函数 (或方法) 定义中的命名实体，它指定函数可以接受的一个参数 (或在某些情况下，是多个参数)。

**Pythonic**　指一个思路或一段代码紧密遵循了 Python 语言最常用的风格和理念，而不是使用其他语言中通用的概念来实现代码。

**REPL**　“读取、求值、打印循环”（read-eval-print loop）的缩写，交互式解释器的另一个名字。在计算器上称为 SHELL。 参见[使用 Python 的解释器](python-interpreter.zh_CN.md)。

<a id="section-6"></a>

## S - T

**sequence（序列）**　一种可迭代对象，它支持通过 `__getitem__()` 特殊方法来使用整数索引进行高效的元素访问，并定义了一个返回序列长度的 `__len__()` 方法。内置序列类型有 [`list`](python-11-builtins.zh_CN.md#api-list), [`str`](python-11-builtins.zh_CN.md#api-str), [`tuple`](python-11-builtins.zh_CN.md#api-tuple) 和 [`bytes`](python-11-builtins.zh_CN.md#api-bytes) 等。

**set comprehension（集合推导式）**　处理一个可迭代对象中的所有或部分元素并返回结果集合的一种紧凑写法。

**slice（切片）**　类型为 [`slice`](python-11-builtins.zh_CN.md#api-slice) 的对象，用于表示序列的一部分。切片对象是在使用抽取标记法的切片形式时创建的，即在方括号内带冒号，比如 `variable_name[1:3:5]`。

**special method（特殊方法）**　一种由 Python 隐式调用的方法，用来对某个类型执行特定操作例如相加等等。

**standard library（标准库）**　作为官方 Python 解释器软件包的组成部分一同发布的包、模块和扩展模块的集合。 参见[Python 标准库](python-library.zh_CN.md)。

**statement（语句）**　语句是程序段（一个代码“块”）的组成单位。一条语句可以是一个表达式或某个带有关键字的结构，例如 `if`、`while` 或 `for`。

**static type checker（静态类型检查器）**　读取并分析 Python 代码以查找类型错误等问题的外部工具。 参见[类型标注](python-16-types.zh_CN.md)。

**subscript（下标）**　下标表达式中方括号内的表达式，例如 `items[3]` 中的 `3`。

**token（词元）**　一个源代码小单元，由词法分析器 (或称 *分词器*) 生成。名称、数字、字符串、运算符、换行符等均由词元来表示。 参见[词法分析](python-02-lexical.zh_CN.md)。

**triple-quoted string（三引号字符串）**　首尾各带三个连续双引号（"）或者单引号（'）的字符串。

**type（类型）**　Python 对象的类型决定它属于什么种类。每个对象都具有特定的类型。

**type hint（类型提示）**　为变量、类属性、函数形参或返回值指定预期类型的标注。 参见[类型标注](python-16-types.zh_CN.md)。
