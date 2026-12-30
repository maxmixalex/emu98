# 10. 语法汇总

下列产生式描述 CASIO Python 接受的语句和表达式。词法单元的构成见[词法分析](python-02-lexical.zh_CN.md)，非终结符、可选项和重复的记法见[引言](python-01-files.zh_CN.md#section-1)。部分限制需要在解析后检查，例如 `return` 所在的代码块和函数参数名的唯一性。

规则通常包含在一行中，但太长的规则可能会被换行：

```text
literal ::= stringliteral | bytesliteral
         | integer | float | imaginary
```

或者，规则可以格式化为第一行以冒号结束，其余每一行以竖线开始。例如：

```text
literal ::=
   | stringliteral
   | bytesliteral
   | integer
   | float
   | imaginary
```

这并不意味着第一个选项是空的。

<a id="section-1"></a>

## 10.1. 文件与语句组

```text
file       ::= (NEWLINE | statement)* ENDMARKER
statement  ::= simple | compound
simple     ::= small (";" small)* [";"] NEWLINE
suite      ::= simple | NEWLINE INDENT statement+ DEDENT
compound   ::= if_stmt | while_stmt | for_stmt | try_stmt
             | with_stmt | function | class_stmt | decorated
```

同一行的语句组只能包含简单语句。嵌套的复合语句必须换行并缩进。`else`、`elif`、`except` 和 `finally` 与引入它们的语句头对齐。

程序还可以通过交互命令或表达式求值进入。交互命令完成后返回提示符。`eval_input` 接受以逗号分隔的表达式，拒绝一般语句。这些入口的执行方式见[顶层组件](python-toplevel.zh_CN.md)。

```text
eval_input ::= expressions NEWLINE* ENDMARKER
```

<a id="section-2"></a>

## 10.2. 简单语句

```text
small      ::= expressions | assignment | augmented
             | "pass" | "break" | "continue"
             | "del" targets | "return" [expressions]
             | "raise" [expr ["from" expr]] | "assert" expr ["," expr]
             | "global" names | "nonlocal" names
             | yield_expr | import_stmt
assignment ::= (targets "=")+ (expressions | yield_expr)
augmented  ::= single augop (expressions | yield_expr)
targets    ::= target ("," target)* [","]
target     ::= single | "(" targets ")" | "[" targets "]"
             | "*" target
single     ::= NAME | primary "." NAME | primary "[" slices "]"
names      ::= NAME ("," NAME)*
yield_expr ::= "yield" [expressions | "from" expr]
```

`augop` 表示 `+=`、`-=` 等增强赋值运算符。目标可以是名称、属性或下标。展开赋值的同一层最多有一个带星号的目标。

```text
augop ::= "+=" | "-=" | "*=" | "/=" | "//=" | "%=" | "**="
        | "<<=" | ">>=" | "&=" | "^=" | "|="
```

每层解包目标最多出现一个星号。`a, (b, *c) = data` 的外层接收两项，内层允许长度变化。星号目标必须位于解包上下文中。`+=` 的目标只能是一个存储位置。调用和字面值本身不能作为赋值目标，但 `f()[i]` 可以选中一个可修改的元素。

<a id="section-3"></a>

## 10.3. 导入与绑定

```text
import_stmt ::= "import" module_as ("," module_as)*
              | "from" module "import" imported
module      ::= NAME ("." NAME)*
module_as   ::= module ["as" NAME]
imported    ::= "*" | aliases | "(" aliases [","] ")"
aliases     ::= alias ("," alias)*
alias       ::= NAME ["as" NAME]
```

解析器可以识别由点分隔的名称。能否加载相应模块由解释器的导入器决定。Emu98 对本地模块的定位规则见[导入系统](python-10-modules.zh_CN.md)。

在 `from sensors import (low, high,)` 中，外层括号允许末尾多一个逗号。`import sensors as s` 则由 `module_as` 产生，绑定的名称是 `s`。语法中的点号属于 `module`，`as` 后只接受单个名称。

<a id="section-4"></a>

## 10.4. 复合语句

```text
if_stmt    ::= "if" expr ":" suite ("elif" expr ":" suite)*
               ["else" ":" suite]
while_stmt ::= "while" expr ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" expressions ":" suite
               ["else" ":" suite]
try_stmt   ::= "try" ":" suite (handlers | final)
handlers   ::= handler+ ["else" ":" suite] [final]
handler    ::= "except" [expr ["as" NAME]] ":" suite
final      ::= "finally" ":" suite
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expr ["as" target]
function   ::= "def" NAME "(" [parameters] ")" ["->" expr] ":" suite
class_stmt ::= "class" NAME ["(" [arguments] ")"] ":" suite
```

函数和类定义之前可有装饰器。参数形式与实参的对应关系见[函数定义与调用](python-08-functions.zh_CN.md)。无异常类型的 `except` 只能放在最后一个处理器的位置。

```text
decorator  ::= "@" module ["(" [arguments] ")"] NEWLINE
decorated  ::= decorator+ (function | class_stmt)
parameters ::= parameter ("," parameter)* [","]
parameter  ::= named ["=" expr] | "*" [named] | "**" named
named      ::= NAME [":" expr]
arguments  ::= argument ("," argument)* [","]
argument   ::= expr [comp_for] | NAME "=" expr | "*" expr | "**" expr
```

形参名必须唯一。在位置参数中，有默认值的形参之后不能再出现必需形参。单独的 `*` 引出仅限关键字传入的形参。具名的 `*args` 还会收集多余的位置实参。`**kwargs` 必须放在最后。`lambda` 的形参顺序相同，但不带注解。依赖实际调用才能确定的错误见[参数绑定](python-08-functions.zh_CN.md#section-2)。

独立位置实参须在普通关键字实参之前。生成器表达式若与其他实参并列，必须有自己的圆括号。每个实参列表最多包含一个 `*expr` 和一个 `**expr`。见[调用与参数绑定](python-08-functions.zh_CN.md#section-2)。

<a id="section-5"></a>

## 10.5. 表达式

```text
expressions ::= expr ("," expr)* [","]
expr        ::= or_test ["if" or_test "else" expr]
              | "lambda" [lambda_params] ":" expr
or_test     ::= and_test ("or" and_test)*
and_test    ::= not_test ("and" not_test)*
not_test    ::= "not" not_test | comparison
comparison  ::= bit_or (comp_op bit_or)*
bit_or      ::= bit_xor ("|" bit_xor)*
bit_xor     ::= bit_and ("^" bit_and)*
bit_and     ::= shift ("&" shift)*
shift       ::= sum (("<<" | ">>") sum)*
sum         ::= term (("+" | "-") term)*
term        ::= factor (("*" | "/" | "//" | "%") factor)*
factor      ::= ("+" | "-" | "~") factor | power
power       ::= primary ["**" factor]
primary     ::= atom trailer*
trailer     ::= "." NAME | "[" slices "]" | "(" [arguments] ")"
slices      ::= subscript ("," subscript)* [","]
subscript   ::= expr | [expr] ":" [expr] [":" [expr]]
```

`comp_op` 包括关系运算符、相等性测试、`is`、`is not`、`in` 和 `not in`。原子包含名称、字面值和容器显示式。切片语法相同，允许的步长随对象类型而异，见[序列类型](python-12-methods.zh_CN.md#section-2)。

```text
lambda_params ::= lambda_param ("," lambda_param)* [","]
lambda_param  ::= NAME ["=" expr] | "*" [NAME] | "**" NAME
comp_op       ::= "<" | ">" | "==" | ">=" | "<=" | "!="
                | "in" | "not" "in" | "is" ["not"]
atom          ::= NAME | NUMBER | STRING+ | "None" | "True" | "False"
                | "..." | "(" [display | yield_expr] ")"
                | "[" [display] "]" | "{" [mapping | display] "}"
display       ::= expr comp_for | expressions
mapping       ::= pair comp_for | pair ("," pair)* [","]
pair          ::= expr ":" expr
comp_for      ::= "for" targets "in" or_test [comp_iter]
comp_iter     ::= comp_for | "if" or_test [comp_iter]
```

定界符决定显示式的种类。空圆括号产生空元组，空花括号产生空字典。用冒号分隔键和值时得到字典显示式。圆括号中的推导式产生生成器。生成器表达式是调用的唯一实参时，可直接使用调用的括号，例如 `sum(x*x for x in data)`。

这里 `expressions` 以一个 `expr` 开始，因而单独一个逗号无法构成表达式列表。空的 `()` 由 `atom` 的可选部分产生。`(value)` 保留 `value` 本身，`(value,)` 取 `expressions` 末尾的可选逗号而构成单项元组。`(x for x in data)` 则使用 `display` 的第一种形式，得到生成器表达式。

<a id="section-6"></a>

## 10.6. 从产生式分析表达式

在 `a[i + 1].f(x) ** -2` 中，原子 `a` 后面依次接下标、属性访问和调用三个后缀，合成一个初级表达式。幂运算右侧允许带符号的因子，所以负号属于指数。若把负号放到 `a` 之前，它将作用于整个幂运算的结果。

```python
print(2 ** 3 ** 2)    # 512
print((2 ** 3) ** 2)  # 64
print(-2 ** 2)        # -4
print(2 ** -2)        # 0.25
```

连续加减和连续乘除从左向右结合。幂的右操作数本身又可以包含幂运算，因此连续求幂从右向左结合。连续比较逐对进行，遇到第一个假值即停止。各操作数实际求值的先后见[求值顺序](python-05-expressions.zh_CN.md#section-6)。
