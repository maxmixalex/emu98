# 1. Introduction

This reference specifies the syntax and semantics of programs executed by MicroPython. Chapters 2 to 9 cover tokens, objects, execution, imports, expressions, statements and program entry points. Chapter 10 collects the grammar rules. See [The Python Built-in Objects Reference](python-builtins.en.md) and [The Python Standard Library](python-library.en.md) for built-in functions and modules.

<a id="section-1"></a>

## 1.1. Notation

The lexical and syntactic rules use extended Backus-Naur form (EBNF). Each production starts with the name of a nonterminal and `::=`. Symbols on the right match in sequence. Quotes enclose literal characters, a vertical bar separates alternatives, parentheses group terms and brackets enclose optional terms. A trailing `*` denotes zero or more repetitions and `+` one or more.

```text
identifier_list ::= identifier ("," identifier)*
```

For example, `x` and `x, y` match this rule. A trailing comma in `x,` does not. Productions do not describe name resolution or the types required by an operation.

The distinction matters whenever a punctuation mark occurs both in the notation and in the source. In `"[" [items] "]"` the quoted brackets are part of a program. The unquoted pair permits `items` to be omitted. Thus an empty display still contains two tokens, `[` and `]`. In `("," identifier)*` each repetition consumes both the comma and the following name.

The uppercase names `NEWLINE`, `INDENT` and `DEDENT` refer to tokens produced by the lexical analyzer. A newline inside an open pair of parentheses does not produce a statement boundary. See [line structure](python-02-lexical.en.md#section-1).

**Lexical and syntactic definitions**　The lexical analyzer operates on individual characters. The parser operates on the stream of tokens produced by the lexical analyzer. White space that does not give rise to a token such as `INDENT` or `NEWLINE` is discarded. Thus `10 + 3` and `10+3` produce the same three tokens, but the two numbers in `1 03` cannot be combined into an expression by the parser.

**Semantic constraints**　Some constructs belong only in certain blocks. For example, [`break`](python-06-statements.en.md#section-7) has the syntax of a simple statement but cannot appear outside a loop. Other constraints depend on values available only at run time. The subscription `x[0]` can return an item, raise [`IndexError`](python-12-types-exceptions.en.md#api-IndexError) or raise [`TypeError`](python-12-types-exceptions.en.md#api-TypeError) according to whether `x` is a nonempty list, an empty list or an integer.

<a id="section-2"></a>

## 1.2. File conventions

A source file contains the code of a module. Its name in storage memory determines the module name used in an import. The following conventions allow a file to be edited on the calculator and imported by name.

| Item | Recommended for calculator editing |
| --- | --- |
| File name | Start with a letter. Use up to eight ASCII letters or digits, then `.py`. |
| Location | Keep the entry script and modules together in the storage root. |
| Text | Use the ASCII subset of UTF-8. Indent with spaces. |
| On-device editing | Up to 150 lines per file and 127 characters per line |

These limits apply to on-device editing. Emu98 can open longer files. Execution also requires sufficient interpreter memory.

The parts of a file name are subject to different rules. In the file list `series.py` is a storage name. In `import series` the word `series` is an identifier. In `series.values` the dot introduces an attribute name. Including the extension in the import statement would request a module with the hierarchical name `series.py`.

<a id="section-3"></a>

## 1.3. Interpreter profiles

Visibility depends on the namespace containing a name. Built-in names are available without an import. Module names are bound by import statements. Both built-in and [source modules](python-10-modules.en.md) use the same import syntax.

| Source | Names | Reference |
| --- | --- | --- |
| Built-in namespace | `len`, `min`, `ValueError` | `len(seq)` |
| Mathematics and random numbers | `math`, `random` | `math.sin(x)` after `import math` |
| Drawing | `casioplot` | `cp.show_screen()` after `import casioplot as cp` |
| Optional graphics extensions | `turtle`, `matplotlib.pyplot` | See [Compatibility](python-versions.en.md) for availability |

For example, the module-level assignment `len = 4` hides the built-in function. After `import builtins`, `builtins.len` still refers to that function. The calculator does not include `sys`, `os`, `time`, `io`, `json` or `typing` as built-in modules.

<a id="section-4"></a>

## 1.4. From source to execution

Opening a file in the editor, compiling a module and executing its body are separate operations. OPEN can reject an overlong file that RUN can execute. A syntax error anywhere in a module prevents that module's first statement from running. A missing name in a valid expression matters only when execution evaluates the expression.

```python
def choose(use_table):
    if use_table:
        return table[0]
    return 0

print(choose(False))
table = [7]
print(choose(True))
```

Compiling `choose` records a reference to a global name. The first call takes the branch that does not need it, so the program prints `0`. The assignment binds `table` before the second call, which returns `7`. Move the assignment below the second call to obtain [`NameError`](python-12-types-exceptions.en.md#api-NameError). Replace the initializer with `[]` to obtain [`IndexError`](python-12-types-exceptions.en.md#api-IndexError) instead. These failures arise at different stages of the same expression.

Each imported source module is a separate unit of compilation. Execution of the entry file can already be under way when an import encounters a syntax error in another file. A [`try`](python-09-errors.en.md#section-2) in one module can therefore handle a [`SyntaxError`](python-12-types-exceptions.en.md#api-SyntaxError) raised while compiling another. This also applies to a new code block compiled from a string. See [expression input](python-toplevel.en.md#section-4).
