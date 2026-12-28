# CASIO BASIC reference

A CASIO BASIC program is a named sequence of calculator tokens. The operating system interprets the sequence in order. This reference describes the common PRGM language of the monochrome fx-9860G family, its principal commands and their representation in Emu98.

## Language reference

[1. Programs and archives](basic-01-program.en.md)　Names and file formats, Execution order

[2. Lexical analysis and the token stream](basic-02-tokens.en.md)　Keyboard notation, Three horizontal marks, Explicit codes

[3. Expressions and assignment](basic-03-values.en.md)　Expression → target, Grouping rules, Settings that affect results

[4. Statements and evaluation order](basic-04-statements.en.md)　Statement boundaries, Execution trace, Common mistakes

[5. Conditional execution](basic-05-tests.en.md)　Truth values, Condition ⇒ one statement, If block

[6. Iteration](basic-06-loops.en.md)　For, While, Do

[7. Labels and transfers of control](basic-07-labels.en.md)　Lbl and Goto, Isz and Dsz, Menu

[8. Subprograms and termination](basic-08-calls.en.md)　Passing values in variables, Effects of a call

## Built-in commands and functions

[9. Text input and output](basic-09-console.en.md)　Input and display, Getkey

[10. Lists and matrices](basic-10-arrays.en.md)　List, Seq, Sum and Prod, Mat

[11. String operations](basic-11-strings.en.md)　String functions, StrSrc, StrJoin

[12. Graphics and coordinate systems](basic-12-graphics.en.md)　Graph coordinates, Screen coordinates

[13. Numeric functions](basic-13-numbers.en.md)　Whole and fractional parts, Powers, exponentials and angles, RanInt

[14. Statistics and matrix operations](basic-14-transform.en.md)　List results, Mutation and return values, Dimension checks

## Debugger reference

[15. Source locations and breakpoints](basic-15-debug.en.md)　Link commands, Program editor shortcuts, Error lookup

## Notation

A production gives the name of a syntactic category to the left of `::=`. Quoted text denotes a literal spelling. Juxtaposition denotes a sequence, `|` introduces an alternative, square brackets enclose an optional part, `*` allows zero or more occurrences and `+` requires at least one. Parentheses group alternatives. In a call signature, square brackets indicate optional arguments. In program listings, enter brackets literally.
