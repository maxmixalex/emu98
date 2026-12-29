# 11. 语法汇总

[CASIO Python](python.zh_CN.md) » [语言参考](python-language.zh_CN.md) » 11. 语法汇总  |  [上一页](python-10-modules.zh_CN.md)  |  [下一页](python-16-types.zh_CN.md)

本页合并前面各章的主要产生式，以便查阅语句的嵌套关系。词法单元的具体写法见[词法分析](python-02-lexical.zh_CN.md)。可省略部分用方括号标出，带引号的标点按字面输入。部分限制需要在解析后检查，例如 `return` 所在的代码块和函数参数名的唯一性。

## 11.1. 文件与语句组

```text
file       ::= (NEWLINE | statement)* ENDMARKER
statement  ::= simple | compound
simple     ::= small (";" small)* [";"] NEWLINE
suite      ::= simple | NEWLINE INDENT statement+ DEDENT
compound   ::= if_stmt | while_stmt | for_stmt | try_stmt
             | with_stmt | function | class_stmt
```

同一行的语句组只能包含简单语句。嵌套的复合语句必须换行并缩进。`else`、`elif`、`except` 和 `finally` 与引入它们的语句头对齐。

## 11.2. 简单语句

```text
small      ::= expressions | assignment | augmented
             | "pass" | "break" | "continue"
             | "del" targets | "return" [expressions]
             | "raise" [expr] | "assert" expr ["," expr]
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

## 11.3. 导入与绑定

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

## 11.4. 复合语句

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

## 11.5. 表达式

```text
expressions ::= expr ("," expr)* [","]
expr        ::= or_test ["if" or_test "else" expr]
              | "lambda" [parameters] ":" expr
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
