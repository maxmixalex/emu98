# E98MACRO BASIC reference

An E98MACRO BASIC source file defines a sequence of keyboard events. Each playback starts at the first top-level statement. A procedure body is executed only by a call. A macro has no variables, return values or implicit loop.

The two read-only properties are `Calc.IsOn` and `Calc.Rom.Series`. A key name denotes a physical key on the current calculator.

## Language reference

[1. Lexical analysis](macro-01-source.en.md)　Macro editor shortcuts, One statement per line, Procedure names

[2. Key events](macro-02-keys.en.md)　TAP, HOLD, Key names

[3. Time and delays](macro-03-time.en.md)　WAIT, Duration literals, Execution order

[4. Conditional statements](macro-04-branches.en.md)　Read-only properties, IF, SELECT CASE

[5. Procedure definitions and calls](macro-05-calls.en.md)　SUB, CALL, STOP

[6. Full grammar and implementation limits](macro-06-grammar.en.md)　Limits, Static restrictions

## Using the interpreter

[7. The recorder and the player](macro-07-playback.en.md)　Recorded actions, Preview and playback, Diagnostics

## Notation

A production gives the name of a syntactic category to the left of `::=`. Quoted text denotes a literal spelling. Juxtaposition denotes a sequence, `|` introduces an alternative, square brackets enclose an optional part, `*` allows zero or more occurrences and `+` requires at least one. Parentheses group alternatives. In a call signature, square brackets indicate optional arguments. In program listings, enter brackets literally.
