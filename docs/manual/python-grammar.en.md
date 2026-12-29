# 11. Grammar summary

[CASIO Python](python.en.md) » [Language reference](python-language.en.md) » 11. Grammar summary  |  [Previous](python-10-modules.en.md)  |  [Next](python-16-types.en.md)

These productions collect the main constructs of the preceding chapters to show how statements nest. See [lexical analysis](python-02-lexical.en.md) for tokens. Square brackets mark optional parts. Quoted punctuation stands for literal characters. Some constraints require additional checks, such as the enclosing block of a `return` statement and uniqueness of parameter names.

## 11.1. Files and suites

```text
file       ::= (NEWLINE | statement)* ENDMARKER
statement  ::= simple | compound
simple     ::= small (";" small)* [";"] NEWLINE
suite      ::= simple | NEWLINE INDENT statement+ DEDENT
compound   ::= if_stmt | while_stmt | for_stmt | try_stmt
             | with_stmt | function | class_stmt
```

A one-line suite contains only simple statements. A nested compound statement requires a new, indented line. Align `else`, `elif`, `except` and `finally` with their introducing statement.

## 11.2. Simple statements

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

The symbol `augop` stands for an augmented assignment operator such as `+=` or `-=`. A single target can be a name, attribute or subscription. At most one target at each unpacking level may be starred.

## 11.3. Import and binding

```text
import_stmt ::= "import" module_as ("," module_as)*
              | "from" module "import" imported
module      ::= NAME ("." NAME)*
module_as   ::= module ["as" NAME]
imported    ::= "*" | aliases | "(" aliases [","] ")"
aliases     ::= alias ("," alias)*
alias       ::= NAME ["as" NAME]
```

The parser recognizes dotted names. The interpreter’s importer determines which of them can be loaded. See the [import system](python-10-modules.en.md) for local module discovery.

## 11.4. Compound statements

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

Decorators may precede function and class definitions. See [function definitions and calls](python-08-functions.en.md) for parameter binding. A bare `except` must be the last handler.

## 11.5. Expressions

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

The comparison operators include ordering, equality, `is`, `is not`, `in` and `not in`. Atoms include names, literals and container displays. Supported slice strides depend on the object, as described under [sequence types](python-12-methods.en.md#section-2).
