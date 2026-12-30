# Casio BASIC documentation

Casio BASIC is the programming language of PRGM mode. The first chapter develops a compound interest calculation into a program with input, storage and iteration. The following chapters describe the language, built-in commands and debugger.

## Programming the calculator

- [1. Programs and archives](basic-01-program.en.md)
  - [A first program](basic-01-program.en.md#section-1)
  - [Compounding the interest](basic-01-program.en.md#section-2)
  - [Program names and files](basic-01-program.en.md#section-3)

## Language reference

- [2. Lexical analysis and the token stream](basic-02-tokens.en.md)
  - [From source to program](basic-02-tokens.en.md#section-1)
  - [Keyboard notation](basic-02-tokens.en.md#section-2)
  - [Three horizontal marks](basic-02-tokens.en.md#section-3)
  - [Explicit codes](basic-02-tokens.en.md#section-4)
  - [Token identity](basic-02-tokens.en.md#section-5)
  - [Commands and strings](basic-02-tokens.en.md#section-6)
  - [Exchanging source](basic-02-tokens.en.md#section-7)

- [3. Expressions and assignment](basic-03-values.en.md)
  - [Expression → target](basic-03-values.en.md#section-1)
  - [Grouping rules](basic-03-values.en.md#section-2)
  - [Settings that affect results](basic-03-values.en.md#section-3)
  - [Exchanging two values](basic-03-values.en.md#section-4)
  - [Elements and whole objects](basic-03-values.en.md#section-5)

- [4. Statements and evaluation order](basic-04-statements.en.md)
  - [Statement boundaries](basic-04-statements.en.md#section-1)
  - [Execution trace](basic-04-statements.en.md#section-2)
  - [Common mistakes](basic-04-statements.en.md#section-3)
  - [Continuing after a display](basic-04-statements.en.md#section-4)
  - [Statements and source lines](basic-04-statements.en.md#section-5)

- [5. Conditional execution](basic-05-tests.en.md)
  - [Truth values](basic-05-tests.en.md#section-1)
  - [Guarding one statement](basic-05-tests.en.md#section-2)
  - [If](basic-05-tests.en.md#section-3)
  - [Evaluating an expression only in its domain](basic-05-tests.en.md#section-4)

- [6. Iteration](basic-06-loops.en.md)
  - [For](basic-06-loops.en.md#section-1)
  - [While](basic-06-loops.en.md#section-2)
  - [Do](basic-06-loops.en.md#section-3)
  - [Break](basic-06-loops.en.md#section-4)
  - [Processing a sequence of inputs](basic-06-loops.en.md#section-5)

- [7. Labels and transfers of control](basic-07-labels.en.md)
  - [Lbl and Goto](basic-07-labels.en.md#section-1)
  - [Isz and Dsz](basic-07-labels.en.md#section-2)
  - [Menu](basic-07-labels.en.md#section-3)
  - [Returning to a menu](basic-07-labels.en.md#section-4)

- [8. Subprograms and termination](basic-08-calls.en.md)
  - [Passing values in variables](basic-08-calls.en.md#section-1)
  - [Calls and returns](basic-08-calls.en.md#section-2)
  - [Nesting and shared variables](basic-08-calls.en.md#section-3)

## Built-in commands and functions

- [9. Text input and output](basic-09-console.en.md)
  - [Input and display](basic-09-console.en.md#section-1)
  - [Getkey](basic-09-console.en.md#section-2)
  - [Locate](basic-09-console.en.md#section-3)
  - [Counting a press once](basic-09-console.en.md#section-4)

- [10. Lists and matrices](basic-10-arrays.en.md)
  - [List](basic-10-arrays.en.md#section-1)
  - [Seq, Sum and Prod](basic-10-arrays.en.md#section-2)
  - [Mat](basic-10-arrays.en.md#section-3)
  - [Converting lists and matrices](basic-10-arrays.en.md#section-4)
  - [Answer memories and deletion](basic-10-arrays.en.md#section-5)

- [11. String operations](basic-11-strings.en.md)
  - [String functions](basic-11-strings.en.md#section-1)
  - [StrSrc](basic-11-strings.en.md#section-2)
  - [StrJoin](basic-11-strings.en.md#section-3)
  - [StrCmp, StrUpr and StrLwr](basic-11-strings.en.md#section-4)
  - [StrRotate and StrShift](basic-11-strings.en.md#section-5)
  - [Exp](basic-11-strings.en.md#section-6)

- [12. Graphics and coordinate systems](basic-12-graphics.en.md)
  - [Graph coordinates](basic-12-graphics.en.md#section-1)
  - [Screen coordinates](basic-12-graphics.en.md#section-2)
  - [Points, lines and circles](basic-12-graphics.en.md#section-3)
  - [Joining data points](basic-12-graphics.en.md#section-4)
  - [Function and statistical graphs](basic-12-graphics.en.md#section-5)

- [13. Numeric functions](basic-13-numbers.en.md)
  - [Whole and fractional parts](basic-13-numbers.en.md#section-1)
  - [Powers, exponentials and angles](basic-13-numbers.en.md#section-2)
  - [RanInt](basic-13-numbers.en.md#section-3)
  - [Common divisors and multiples](basic-13-numbers.en.md#section-4)
  - [Factorials, permutations and combinations](basic-13-numbers.en.md#section-5)
  - [Display precision and rounding](basic-13-numbers.en.md#section-6)

- [14. Statistics and matrix operations](basic-14-transform.en.md)
  - [List results](basic-14-transform.en.md#section-1)
  - [Mutation and return values](basic-14-transform.en.md#section-2)
  - [Dimension checks](basic-14-transform.en.md#section-3)
  - [Median with frequencies](basic-14-transform.en.md#section-4)
  - [Row operations](basic-14-transform.en.md#section-5)
  - [Solving a system with an augmented matrix](basic-14-transform.en.md#section-6)

## Debugging in Emu98

- [15. Source locations and breakpoints](basic-15-debug.en.md)
  - [Link commands](basic-15-debug.en.md#section-1)
  - [Program editor shortcuts](basic-15-debug.en.md#section-2)
  - [Error lookup](basic-15-debug.en.md#section-3)
  - [Conditional breakpoints](basic-15-debug.en.md#section-4)
  - [Finding and replacing text](basic-15-debug.en.md#section-5)

## Notation

A production gives the name of a syntactic category to the left of `::=`. Quoted text denotes a literal spelling. Juxtaposition denotes a sequence, `|` introduces an alternative, square brackets enclose an optional part, `*` allows zero or more occurrences and `+` requires at least one. Parentheses group alternatives. In a call signature, square brackets indicate optional arguments. In program listings, enter brackets literally.
