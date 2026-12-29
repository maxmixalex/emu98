# CASIO Python documentation

This manual covers PYTHON mode on the fx-9750GIII, fx-9860GIII and Graph 35+E II. These calculators run a port of MicroPython. Start with the [module index](python-modules.en.md) to check availability on your model.

A program is a plain text file with the extension `.py`. The shell can evaluate a single expression, while a stored program executes its statements in order. This example uses the same integer division, loop and output operations on all three calculators.

```python
for seconds in [59, 60, 367]:
    minutes, rest = divmod(seconds, 60)
    print("{}:{:02d}".format(minutes, rest))
```

The output is `0:59`, `1:00` and `6:07` on separate lines. The first two readings straddle a minute boundary. The last demonstrates a one-digit remainder padded to two characters. A script needs an explicit output operation such as `print`. To try only the arithmetic in SHELL, enter `divmod(367, 60)` and press EXE.

The calculator supplies the names `divmod` and `print` without an import. `format` belongs to the string immediately before the dot. Functions in a module such as `math` need an import. The reference pages use these distinctions to organize definitions by built-in name, receiver type and module.

<a id="section-1"></a>

## Getting started

- [Versions and compatibility](python-versions.en.md)
  - Features by model, syntax differences and changes to make when porting programs.
- [The Python tutorial](python-tutorial.en.md)
  - From an expression to a reusable program. Each lesson includes runnable examples and exercises.
- [Using the calculator and Emu98](python-using.en.md)
  - Edit files on the calculator, use the shell and debug a project on your computer.

<a id="section-2"></a>

## Reference manuals

- [Library reference](python-library.en.md)
  - [Built-in functions](python-11-builtins.en.md), [built-in types](python-12-methods.en.md), [built-in exceptions](python-12-types-exceptions.en.md), mathematics and graphics.
- [Language reference](python-language.en.md)
  - Lexical analysis, objects, execution, expressions, statements and the [grammar summary](python-grammar.en.md).
- [Static typing and annotations](python-16-types.en.md)
  - Supported annotations, editor inference and local type stubs.

<a id="section-3"></a>

## Topic guides and questions

- [Topic guides](python-howto.en.md)
  - Root finding, statistics, coordinate transformations and memory use.
- [Frequently asked questions](python-faq.en.md)
  - Diagnose a problem by its symptoms or exception type.

<a id="section-4"></a>

## Indices and search

- [Global module index](python-modules.en.md)
- [General index](python-index.en.md)
- [Glossary](python-glossary.en.md)
- [Searching this manual](python-search.en.md)
- [Complete table of contents](python-contents.en.md)
