# 3. Expressions and assignment

```text
assignment ::= expression "→" target
target     ::= variable | list_item | matrix_item | list | matrix | string_var
```

## Expression → target

Evaluate the left side and store it in the variable, list, matrix, element or string on the right. Numeric variables include A through Z, 𝚛 and θ. Choose 𝚛 (CD) from the symbol table. Other modes share these variables. Initialize them on entry. Later calculations can overwrite the last result in Ans.

| Expression | Effect |
| --- | --- |
| `0→A~D` | Clear A, B, C and D |
| `A+1→A` | Increment A |
| `Abs A` | Absolute value |
| `Int A`　`Frac A` | Truncate towards zero, signed fractional part |
| `Ran#` | Pseudorandom value from 0 up to but excluding 1 |

## Grouping rules

Evaluate inner parentheses, subscripts and function arguments first. Suffixes such as square and factorial precede powers. Thus `-2²` gives −4 and `(-2)²` gives 4. Explicit products and quotients precede sums and differences. Arithmetic precedes comparisons, then logic.

The **Imp Multi** setting can affect an implied product. Use `6÷(2×A)` for a denominator of 2A or `(6÷2)×A` to divide by 2 before multiplying.

## Settings that affect results

| Command | Effect |
| --- | --- |
| `Deg`　`Rad`　`Gra` | Set angle units. A right angle is 90, π÷2 or 100 respectively. |
| `Fix`　`Sci`　`Norm` | Select decimal places, scientific significant digits or normal display. |
| `Rnd` | Round to display precision. Display format alone retains extra internal digits. |
| `Dec`　`Hex`　`Bin`　`Oct` | Select a base in base calculations. Lowercase bit operations have distinct tokens. |

[Table of contents](basic.en.md)　[‹ Lexical analysis and the token stream](basic-02-tokens.en.md)　[Statements and evaluation order ›](basic-04-statements.en.md)
