# Tables, dynamic graphs and recurrence settings

The following PRGM tokens apply to the fx-9860GII 2.11 and fx-9860GIII 3.50. TABLE takes equally spaced values or a list. DYNA and RECUR require the corresponding modes, absent on fx-7400GII and fx-7400GIII. Setup statements affect subsequent operations without returning a value. Read range variables directly or assign new values.

Select Y1=X² in the first TABLE area. This program gives five squares. After `VarList` selects irregularly spaced inputs, F Start, F End and F pitch keep their values. They control table generation again after `VarRange`.

```basic
VarRange
1->F Start:5->F End:1->F pitch
DispF-Tbl
```

Unlike a function table, each new row of a recurrence may depend on the preceding row. Suppose a balance doubles each period before a deposit of 1. Starting with 1 gives the terms 1, 3 and 7. The notation below is for PRGM on the calculator. Enter subscripted formulas and initial values from the RECUR menu. Ordinary letters and digits do not form those tokens. Deselect other recurrences first. This example replaces sequence a and the range settings.

```text
aₙ₊₁Type
"2aₙ+1"->aₙ₊₁
Sel a1
1->a1
1->R Start:6->R End
R SelOn aₙ₊₁
DispR-Tbl
```

The sixth term should be 63. Insert `ΣdispOn` just before the last line to compare the balance each period with the running sum.

## F Start

Set the argument in the first row. Negative and fractional values are allowed.

```basic
1->F Start
```

## F End

Set the limit of the argument. Advancing by the specified pitch need not land exactly on it.

```basic
5->F End
```

## F pitch

Set the nonzero difference between adjacent arguments. Too small a pitch may produce more rows than fit in the table.

```basic
0.5->F pitch
```

## F Result

Recall the function table as a matrix and replace Mat A. Generate the table first and use a model supporting matrices.

```basic
F Result->Mat A
```

## D Var

`D Var variable`

Choose the changing coefficient. First select a formula containing A in DYNA, such as AX². Other coefficients retain their values.

```basic
D Var A
```

## D Start

Set the coefficient for the first frame of a dynamic graph.

```basic
1->D Start
```

## D End

Set the opposite end of the range. Starting at 1 with pitch 1 gives coefficients 1 through 5.

```basic
5->D End
```

## D pitch

Set the nonzero increment of the coefficient. It controls the difference between frames independently of drawing speed.

```basic
1->D pitch
```

## LocusOn

Keep earlier curves visible. Prepare the formula, coefficient and range in DYNA first.

```basic
LocusOn:DrawDyna
```

## LocusOff

Disable the overlay to follow one moving curve. Prepare a dynamic graph first.

```basic
LocusOff:DrawDyna
```

## Y=DrawSpeedNorm

Sample every column of a dynamic Y= plot to inspect narrow peaks.

```basic
Y=DrawSpeedNorm
```

## Y=DrawSpeedHigh

Sample alternate columns of a dynamic Y= plot for speed. Narrow peaks may be missed.

```basic
Y=DrawSpeedHigh
```

## R Start

First integer index in a recurrence table. The displayed range does not supply initial terms.

```basic
1->R Start
```

## R End

Last integer index in the table. Start 1 and end 6 give six terms. Allow enough indices for the initial terms.

```basic
6->R End
```

## R Result

Recall a generated recurrence table as a matrix. The result goes to MatAns and the example replaces Mat B. A missing table causes an error.

```basic
R Result->Mat B
```

## ΣdispOn

Include cumulative sums in a previously configured recurrence table.

```basic
ΣdispOn:DispR-Tbl
```

## ΣdispOff

Hide the cumulative sum columns without changing the recurrence.

```basic
ΣdispOff:DispR-Tbl
```

## R SelOn

`R SelOn formula`

Include a stored first-order recurrence in the table. Supply the corresponding recurrence token.

```basic
R SelOn an+1
```

## R SelOff

`R SelOff formula`

Exclude the specified recurrence from table generation while keeping its formula.

```basic
R SelOff an+1
```

## aₙType

Set the RECUR formula type to calculate terms directly from the index. Enter through TYPE in RECUR.

```text
aₙType
```

## aₙ₊₁Type

Set the RECUR formula type to use one preceding term, with one initial value. Enter through TYPE in RECUR.

```text
aₙ₊₁Type
```

## aₙ₊₂Type

Set the RECUR formula type to use two preceding terms, with two consecutive initial values. Enter through TYPE in RECUR.

```text
aₙ₊₂Type
```

## aₙ

Store a formula for sequence a in RECUR, replacing the previous definition. Use formula tokens and select the type matching aₙ.

```text
aₙType
"n²"->aₙ
```

## a0

Initial value at index 0. Use when starting at 0.

```text
1->a0
```

## aₙ₊₁

Store a formula for sequence a in RECUR, replacing the previous definition. Use formula tokens and select the type matching aₙ₊₁.

```text
aₙ₊₁Type
"2aₙ+1"->aₙ₊₁
```

## a1

Initial value at index 1. First term when starting at 1 or second term for a second-order recurrence starting at 0.

```text
1->a1
```

## aₙ₊₂

Store a formula for sequence a in RECUR, replacing the previous definition. Use formula tokens and select the type matching aₙ₊₂.

```text
aₙ₊₂Type
"aₙ₊₁+aₙ"->aₙ₊₂
```

## a2

Initial value at index 2. Second term of a second-order recurrence starting at 1.

```text
1->a2
```

## aₙStart

Initial position on the WEB graph of a. Change the initial term separately to alter the table.

```basic
0.5->aₙStart
```

## Σaₙ

Select the cumulative sum for a. Define and select a general term in RECUR first. Other types require the sum token matching their index.

```text
Σaₙ
```

## bₙ

Store a formula for sequence b in RECUR, replacing the previous definition. Use formula tokens and select the type matching bₙ.

```text
aₙType
"n²"->bₙ
```

## b0

Initial value at index 0. Use when starting at 0.

```text
1->b0
```

## bₙ₊₁

Store a formula for sequence b in RECUR, replacing the previous definition. Use formula tokens and select the type matching bₙ₊₁.

```text
aₙ₊₁Type
"2bₙ+1"->bₙ₊₁
```

## b1

Initial value at index 1. First term when starting at 1 or second term for a second-order recurrence starting at 0.

```text
1->b1
```

## bₙ₊₂

Store a formula for sequence b in RECUR, replacing the previous definition. Use formula tokens and select the type matching bₙ₊₂.

```text
aₙ₊₂Type
"bₙ₊₁+bₙ"->bₙ₊₂
```

## b2

Initial value at index 2. Second term of a second-order recurrence starting at 1.

```text
1->b2
```

## bₙStart

Initial position on the WEB graph of b. Change the initial term separately to alter the table.

```basic
0.5->bₙStart
```

## Σbₙ

Select the cumulative sum for b. Define and select a general term in RECUR first. Other types require the sum token matching their index.

```text
Σbₙ
```

## cₙ

Store a formula for sequence c in RECUR, replacing the previous definition. Use formula tokens and select the type matching cₙ.

```text
aₙType
"n²"->cₙ
```

## c0

Initial value at index 0. Use when starting at 0.

```text
1->c0
```

## cₙ₊₁

Store a formula for sequence c in RECUR, replacing the previous definition. Use formula tokens and select the type matching cₙ₊₁.

```text
aₙ₊₁Type
"2cₙ+1"->cₙ₊₁
```

## c1

Initial value at index 1. First term when starting at 1 or second term for a second-order recurrence starting at 0.

```text
1->c1
```

## cₙ₊₂

Store a formula for sequence c in RECUR, replacing the previous definition. Use formula tokens and select the type matching cₙ₊₂.

```text
aₙ₊₂Type
"cₙ₊₁+cₙ"->cₙ₊₂
```

## c2

Initial value at index 2. Second term of a second-order recurrence starting at 1.

```text
1->c2
```

## cₙStart

Initial position on the WEB graph of c. Change the initial term separately to alter the table.

```basic
0.5->cₙStart
```

## Σcₙ

Select the cumulative sum for c. Define and select a general term in RECUR first. Other types require the sum token matching their index.

```text
Σcₙ
```

## Sel a0

Select 0 as the initial index in the RECUR range settings. Supply the actual initial values separately.

```text
Sel a0
```

## Sel a1

Select 1 as the initial index in the RECUR range settings. Supply the actual initial values separately.

```text
Sel a1
```
