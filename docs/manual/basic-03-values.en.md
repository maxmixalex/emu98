# 2. Data and expressions

## Variables and storage

The numeric variables are A through Z, 𝚛 and θ. Numbers, lists, matrices and strings have separate storage. `A`, `Mat A` and `Str 1` can coexist. `Ans` holds the most recent result and can be overwritten by subsequent calculations.

```basic
4->A
{A,A²}->List 1
5->A
List 1[2]◢
```

A is 4 when the list is constructed. Assigning a new value to A on line three leaves the stored list at `{4,16}`. See [Lists and matrices](basic-10-arrays.en.md) for changing an individual element.

## Grouping of operations

Parenthesized expressions are evaluated first. Postfix operations such as squaring and factorial bind before powers, explicit multiplication and division before addition and subtraction, arithmetic before comparisons and comparisons before logical operations. `-2²` gives −4 and `(-2)²` gives 4.

With an omitted multiplication sign, the **Imp Multi** setting can affect grouping. Write `6÷(2×A)` to divide 6 by 2A and `(6÷2)×A` to multiply the quotient of 6 and 2 by A. At A equal to 3 the two results are 1 and 9.

## Comparisons and truth values

The operators `=`, `≠`, `<`, `>`, `≤` and `≥` return 1 for a true relation and 0 otherwise. A comparison can participate in arithmetic. In a condition, zero is false and any other number is true.

```basic
?->A
(A>0)-(A<0)◢
```

Positive, zero and negative inputs give 1, 0 and −1 respectively.
