# 1. Introduction

This reference specifies the syntax and semantics of programs executed by CASIO Python. Chapters 2 to 9 cover tokens, objects, execution, imports, expressions, statements and program entry points. Chapter 10 collects the grammar rules. The [library reference](python-library.en.md) describes built-in functions and modules.

<a id="section-1"></a>

## 1.1. Notation

A production defines the name on its left by a sequence on its right. Quoted strings denote literal tokens. A vertical bar separates alternatives. Parentheses group items and square brackets enclose optional items. A star permits zero or more repetitions and a plus requires at least one.

```text
identifier_list ::= identifier ("," identifier)*
```

For example, `x` and `x, y` match this rule. A trailing comma in `x,` does not. Productions do not describe name resolution or the types required by an operation.

The distinction matters whenever a punctuation mark occurs both in the notation and in the source. In `"[" [items] "]"` the quoted brackets are part of a program. The unquoted pair permits `items` to be omitted. Thus an empty display still contains two tokens, `[` and `]`. In `("," identifier)*` each repetition consumes both the comma and the following name.

The uppercase names `NEWLINE`, `INDENT` and `DEDENT` refer to tokens produced by the lexical analyzer. A newline inside an open pair of parentheses does not produce a statement boundary. See [line structure](python-02-lexical.en.md#section-1).

**Lexical and syntactic rules**　Lexical rules recognize tokens in a stream of characters. For example, `digit+` matches the decimal digits `103`. A space ends the match. Syntax rules combine tokens into expressions and statements. `10 + 3` and `10+3` have the same three tokens. In `1 03` two adjacent numbers cannot form an expression.

**Semantic constraints**　Some constructs belong only in certain blocks. For example, `break` has the syntax of a simple statement but cannot appear outside a loop. Other constraints depend on values available only at run time. The subscription `x[0]` can return an item, raise `IndexError` or raise `TypeError` according to whether `x` is a nonempty list, an empty list or an integer.

<a id="section-2"></a>

## 1.2. File conventions

Choose CASIO Python under **Tools → Program editor**. A loaded ROM without PYTHON mode disables that choice.

| Item | Recommended for calculator editing |
| --- | --- |
| File name | Start with a letter. Use up to eight ASCII letters or digits, then `.py`. |
| Location | Keep the entry script and modules together in the storage root. |
| Text | Use the ASCII subset of UTF-8. Indent with spaces. |
| Calculator editor | The fx-9750GIII 3.50 editor accepts 150 lines of 127 characters each. |

These limits apply to on-device editing. Emu98 can open longer files. Execution also requires sufficient interpreter memory.

The parts of a file name are subject to different rules. In the file list `series.py` is a storage name. In `import series` the word `series` is an identifier. In `series.values` the dot introduces an attribute name. Including the extension in the import statement would request a module with the hierarchical name `series.py`.

<a id="section-3"></a>

## 1.3. Interpreter profiles

OS 3.50 and 3.71 provide the following built-in modules. A project can supply additional [modules](python-10-modules.en.md) as source files.

| Module | fx-9750GIII | fx-9860GIII | Graph 35+E II |
| --- | --- | --- | --- |
| `builtins`, `math`, `random`, `casioplot` | Yes | Yes | Yes |
| `turtle`, `matplotlib.pyplot` | No | No | Yes |
| `typing`, `sys`, `os`, `time`, `io`, `json` | No | No | No |

The objects in `builtins` can also be accessed by unqualified names. A module assignment can hide one of these names, but the object remains accessible as an attribute after `import builtins`. Members of `math` and `random` require an import. For example, evaluating `math.sin` requires a binding for `math` in a scope visible at that point.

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

Compiling `choose` records a reference to a global name. The first call takes the branch that does not need it, so the program prints `0`. The assignment binds `table` before the second call, which returns `7`. Move the assignment below the second call to obtain `NameError`. Replace the initializer with `[]` to obtain `IndexError` instead. These failures arise at different stages of the same expression.

Each imported source module is a separate unit of compilation. Execution of the entry file can already be under way when an import encounters a syntax error in another file. A `try` in one module can therefore handle a `SyntaxError` raised while compiling another. This also applies to a new code block compiled from a string. See [expression input](python-toplevel.en.md#section-4).
