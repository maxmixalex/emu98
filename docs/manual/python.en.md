# CASIO Python reference

CASIO Python on the monochrome GIII is an adaptation of MicroPython 1.9.4. The language reference specifies syntax and evaluation. The library reference describes the objects supplied by the calculator. The final chapters describe services provided by Emu98.

## The Python language reference

[1. Source files and the execution environment](python-01-files.en.md)　File conventions, Execution on import, Interpreter profiles

[2. Lexical analysis](python-02-lexical.en.md)　Names and indentation, Literal forms, Logical lines

[3. Data model and containers](python-03-collections.en.md)　Choosing a container, Indices and slices, Sharing and shallow copies

[4. Execution model and name binding](python-04-scope.en.md)　Lookup and assignment, Closure lifetime, Classes and instances

[5. Expressions](python-05-expressions.en.md)　Binding and unpacking, Operators from high to low precedence, Truth and short circuits

[6. Simple statements](python-06-statements.en.md)　Assignment targets, Augmented assignment, del

[7. Compound statements](python-07-flow.en.md)　if, elif and else, Iteration and early exits, List comprehensions

[8. Function definitions and calls](python-08-functions.en.md)　def, Calls and argument binding, return

[9. Exceptions and console I/O](python-09-errors.en.md)　Console operations, try statement, Common exceptions

[10. The import system](python-10-modules.en.md)　import and from, Two-file project, How F5 collects dependencies

## The calculator standard library

[11. Built-in functions](python-11-builtins.en.md)　int, range, Reductions and iteration

[12. Built-in types and methods](python-12-methods.en.md)　list, dict, str

[13. math and random](python-13-math.en.md)　math, random

[14. casioplot](python-14-plot.en.md)　Coordinates and color, Drawing functions

[15. Graph 35+E II graphics modules](python-15-graph.en.md)　turtle, pyplot

## The Emu98 development environment

[16. Annotations and static analysis](python-16-types.en.md)　Function annotations, Literal, Runtime boundaries

[17. Editing and navigation](python-17-editor.en.md)　Source navigation, Static types and live values, Color schemes

[18. Multi-file debugging](python-18-debug.en.md)　Start and control execution, Inspect the call stack

## Notation

A production gives the name of a syntactic category to the left of `::=`. Quoted text denotes a literal spelling. Juxtaposition denotes a sequence, `|` introduces an alternative, square brackets enclose an optional part, `*` allows zero or more occurrences and `+` requires at least one. Parentheses group alternatives. In a call signature, square brackets indicate optional arguments. In program listings, enter brackets literally.

## Reference versions

CASIO fx-9750GIII / fx-9860GIII Software User’s Guide, chapter 14, PYTHON. The module table also covers Graph 35+E II. Syntax examples use the interpreter on the calculator except where editor-only types are explicitly identified.
