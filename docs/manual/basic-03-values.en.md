# 2. Data and expressions

An expression evaluates to a value. `A+1` has two numeric operands and a numeric result. `List 1+1` adds the scalar to each element and produces a list. Between strings `+` constructs a longer string. The types and dimensions of the operands determine which operation is defined.

## Numbers and precision

Real arithmetic accepts integral and fractional values. Scalar storage holds a 15-digit mantissa with a two-digit exponent. The display often shows fewer digits. `Fix` changes the display format while subsequent operations use the stored value. An explicit rounding operation is needed to change that value. For example, rounding individual prices before summing them can differ by a cent from rounding the total.

```basic
1÷3->A
RndFix(A,2)->B
3×B◢
3×A◢
```

B is 0.33 and three times B is 0.99. A retains more digits and three times A displays as 1 at ordinary precision. When a small difference governs termination of a loop, choose a tolerance appropriate to the data, for example `Abs (A-B)<0.0001`.

In real mode the square root of a negative number is outside its domain. Where complex arithmetic is available, rectangular form represents a number by its real and imaginary parts and polar form by magnitude and argument. The angle unit matters in arguments, trigonometry and coordinate transformations. Division by zero or an intermediate result outside the valid range can still cause Ma ERROR even with numeric operands.

## Shared storage and results

| Kind | Example | Value read |
| --- | --- | --- |
| Scalar | `A` | A single number |
| List | `List 1` | A whole column in the active list file |
| Matrix | `Mat A` | A rectangular array |
| Vector | `Vct A` | Components held in vector memory |
| String | `Str 1` | A sequence of characters |

`A` and `Mat A` designate different storage. In the example, the list is built from the current A before A changes. Its second element remains 16.

```basic
4->A
{A,A²}->List 1
5->A
List 1[2]◢
```

`Ans` accesses the most recent answer. Lists and matrices have their own answer memories. Since intervening calculations can update these locations, assign any result that must survive to a named destination. Leaving a program does not restore its initial variables. See [Strings and compound values](basic-stores.en.md) for indexing, shape and copying.

## Operator precedence

Parentheses determine grouping explicitly. In their absence, operations nearer the top of the table bind more tightly. Consecutive multiplications and divisions of equal priority proceed from left to right. The table gives the linear-input order for GII 2.11 and GIII 3.50. Functions are classified by their position in the expression.

| Priority | Operation | Examples |
| --- | --- | --- |
| 1 | Functions with argument lists, coordinate conversion and references | `Mean(`, `Pol(`, `List` |
| 2 | Postfix functions, angle units and engineering symbols | `²`, `!` |
| 3 | Powers and roots | `^`, indexed root |
| 4 | Fraction notation | Simple or mixed fractions |
| 5 | Implicit products before π, memories or variables | `2π`, `5A` |
| 6 | Prefix functions and negation | `sin`, `Abs`, `Dim`, `Det` |
| 7 | Implicit products before a function or opening parenthesis | `2(A+1)` |
| 8 | Permutations and combinations | `nPr`, `nCr` |
| 9 | Unit conversion | Length conversions, for example |
| 10 | Explicit products, division, integer division and remainder | `×`, `÷` |
| 11 | Addition and subtraction | `+`, `-` |
| 12 | Comparisons | `=`, `≠`, `<`, `>`, `≤`, `≥` |
| 13 | Logical or bitwise conjunction | `And`, `and` |
| 14 | Disjunction, exclusive or and bitwise equivalence | `Or`, `Xor`, `or`, `xor`, `xnor` |

Postfix squaring binds before negation, making `-2²` equal to -4 and `(-2)²` equal to 4. Implicit multiplication also affects the extent of a denominator. The fx-9860GIII and the fx-9750GIII with **Imp Multi** enabled read `6÷2(1+2)` as `6÷(2×(1+2))`, giving 1. With that setting off on the fx-9750GIII, levels 5 and 7 join explicit multiplication and division. The grouping becomes `(6÷2)×(1+2)`, giving 9. Write both the multiplication signs and parentheses around the denominator when moving a program between models.

## Comparisons and truth

A comparison produces 1 for true and 0 for false. In a condition, zero is false and a nonzero number is true. Even where it can be evaluated, `A<B<C` does not express two simultaneous inequalities. Write `A<B And B<C` to compare B with both bounds.

```basic
?->A
(A>0)-(A<0)◢
```

A positive number satisfies the first comparison, a negative number the second, and zero neither. The results are 1, -1 and 0 respectively. If a calculation is defined only for some inputs, such as division by a nonzero quantity, use [If](basic-05-tests.en.md) to select a branch before evaluating the calculation.
