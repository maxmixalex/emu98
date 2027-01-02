# 1. Lexical analysis

A program consists of **tokens**, the units recognized individually by the calculator. The digit 1, variable A, opening parenthesis and command `WhileEnd` each constitute one token. Tokens acquire their roles in expressions and statements. A single command may take several display cells, so the number of letters on the screen gives little indication of its function.

## Names and constants

Ordinary scalar variables are A through Z, r and θ. Adjacent capitals such as `AB` denote a product of two values. Functions, settings and storage areas such as lists have their own name tokens. In `List 2` the number selects the list. In `List 2[3]` the second number selects an element of that list. A program name is quoted and interpreted by `Prog` in the position reserved for the callee.

A decimal numeral contains digits and an optional decimal point. Scientific notation uses a distinct exponent token. The letter E is a variable in its own right. With E set to 4, `2E` evaluates to 8. An unambiguous way to express two thousand is `2×10^3`. The constant π evaluates with the precision held by the calculator.

## Text and delimiters

```text
string  ::= '"' (character | '\"' | '\\')* '"'
comment ::= "'" non_separator*
```

Double quotes delimit text. On systems with string functions use `\"` to include a double quote and `\\` to include one backslash. A colon separates statements outside a string and denotes an ordinary character inside it. String functions count calculator characters. A complete function token counts as one character, an important distinction when extracting text from a formula.

```basic
"A:B"◢
'COUNT:2->A
A◢
```

First the program displays the three characters `A:B`. An apostrophe begins a comment extending to the next carriage return, colon or display separator. Here `COUNT` is the comment and the colon ends it. Consequently the final display is 2. When disabling a whole line of code, account for each statement following a separator.

## Meaning determined by context

A leading negative sign has a single operand to its right. Subtraction requires operands on both sides. Thus `A-(-B)` subtracts the additive inverse of B from A. The operator `=` compares two values, `->` stores a value, and `=>` guards the following statement. All three can participate in one calculation.

```basic
3->A
A=3=>2×A->A
A◢
```

The old value 3 is compared first and used again in the multiplication. Only then is 6 written to A. Spaces or line breaks cannot combine individual letters into a command token. For source spellings and the byte representation of a program see [Source and file formats](basic-files.en.md#section-4).
