# Programs and calculator state

## Why does a second run give a different answer?

A new run starts at the first statement while variables, lists, matrices and settings persist. Initialize sums and counters before the loop. If only one branch assigns a result, check which value is read when execution takes a different branch.

## Why did trigonometric results change in RUN-MAT?

A program can change the angle unit with `Deg`, `Rad` or `Gra`. Inspect the setting and try `sin 90` for degrees or `sin (π÷2)` for radians. Display precision also persists. See [Numeric operations](basic-13-numbers.en.md).
