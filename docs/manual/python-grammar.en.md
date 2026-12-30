# 10. Grammar summary

These productions collect the main constructs of the preceding chapters to show how statements nest. See [lexical analysis](python-02-lexical.en.md) for tokens. Square brackets mark optional parts. Quoted punctuation stands for literal characters. Some constraints require additional checks, such as the enclosing block of a `return` statement and uniqueness of parameter names.

A long production can continue on the next line. The following forms are equivalent. A leading bar on each continuation line does not introduce an empty alternative.

```text
literal ::= stringliteral | bytesliteral
         | integer | float | imaginary
```

```text
literal ::=
   | stringliteral
   | bytesliteral
   | integer
   | float
   | imaginary
```

<a id="section-1"></a>

## 10.1. Files and suites

```text
file       ::= (NEWLINE | statement)* ENDMARKER
statement  ::= simple | compound
simple     ::= small (";" small)* [";"] NEWLINE
suite      ::= simple | NEWLINE INDENT statement+ DEDENT
compound   ::= if_stmt | while_stmt | for_stmt | try_stmt
             | with_stmt | function | class_stmt | decorated
```

A one-line suite contains only simple statements. A nested compound statement requires a new, indented line. Align `else`, `elif`, `except` and `finally` with their introducing statement.

Interactive commands and expression evaluation are additional entry points. An interactive command returns control to the prompt. `eval_input` accepts comma-separated expressions and rejects general statements. See [Top-level components](python-toplevel.en.md) for execution rules.

```text
eval_input ::= expressions NEWLINE* ENDMARKER
```

<a id="section-2"></a>

## 10.2. Simple statements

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

The symbol `augop` stands for an augmented assignment operator such as `+=` or `-=`. A single target can be a name, attribute or subscription. At most one target at each unpacking level may be starred.

```text
augop ::= "+=" | "-=" | "*=" | "/=" | "//=" | "%=" | "**="
        | "<<=" | ">>=" | "&=" | "^=" | "|="
```

An unpacking target may contain one star at each level, so `a, (b, *c) = data` has one fixed target in the outer pair and a variable-length part in the inner pair. A starred target must occur in an unpacking context. The target of `+=` is a single storage location. Calls and literal values cannot stand alone as assignment targets, though `f()[i]` can select a mutable item.

<a id="section-3"></a>

## 10.3. Import and binding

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

In `from sensors import (low, high,)` the enclosing parentheses permit a trailing comma. The form `import sensors as s` comes from `module_as` and binds `s`. Dots belong to `module` in the grammar. Only a single name follows `as`.

<a id="section-4"></a>

## 10.4. Compound statements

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

```text
decorator  ::= "@" module ["(" [arguments] ")"] NEWLINE
decorated  ::= decorator+ (function | class_stmt)
parameters ::= parameter ("," parameter)* [","]
parameter  ::= named ["=" expr] | "*" [named] | "**" named
named      ::= NAME [":" expr]
arguments  ::= argument ("," argument)* [","]
argument   ::= expr [comp_for] | NAME "=" expr | "*" expr | "**" expr
```

Parameter names are unique. Among the positional parameters, a required parameter cannot follow a parameter with a default. A single `*` introduces keyword-only parameters. A named `*args` also collects excess positional arguments. A `**kwargs` parameter comes last. Lambda parameters use the same ordering without annotations. See [argument binding](python-08-functions.en.md#section-2) for errors that depend on the actual arguments.

Individual positional arguments precede ordinary keyword arguments. A generator expression needs its own parentheses when other arguments are present. An argument list accepts at most one `*expr` and one `**expr`. See [Calls and argument binding](python-08-functions.en.md#section-2).

<a id="section-5"></a>

## 10.5. Expressions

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

The comparison operators include ordering, equality, `is`, `is not`, `in` and `not in`. Atoms include names, literals and container displays. Supported slice strides depend on the object, as described under [sequence types](python-12-methods.en.md#section-2).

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

The delimiters select the kind of display. Empty parentheses produce an empty tuple. Empty braces produce an empty dictionary. A colon separating key and value selects a dictionary display. Parenthesized comprehension syntax yields a generator. A generator expression used as the sole argument of a call may share the call's parentheses, as in `sum(x*x for x in data)`.

Here `expressions` begins with an `expr`, so a comma alone cannot form an expression list. Empty `()` comes from the optional part in `atom`. The grouping `(value)` preserves `value` itself, while `(value,)` takes the optional trailing comma in `expressions` to form a one-item tuple. The form `(x for x in data)` uses the first alternative of `display` and yields a generator expression.

<a id="section-6"></a>

## 10.6. Reading a derivation

In `a[i + 1].f(x) ** -2` the primary consists of the atom `a` and three trailers. They select an item, retrieve its attribute and call that attribute. The power rule takes a factor on its right, so the minus belongs to the exponent. Putting the minus before `a` would apply it to the entire power.

```python
print(2 ** 3 ** 2)    # 512
print((2 ** 3) ** 2)  # 64
print(-2 ** 2)        # -4
print(2 ** -2)        # 0.25
```

Repeated additive and multiplicative operators group from the left. By contrast, the right operand of a power can itself contain another power. Comparison chains are evaluated pair by pair and stop at the first false comparison. See [evaluation order](python-05-expressions.en.md#section-6) for the order in which the operand expressions run.
