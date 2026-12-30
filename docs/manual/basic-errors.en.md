# Calculator error messages

## Syntax ERROR and Go ERROR

For Syntax ERROR, read from the preceding separator. Check brackets, quotes, argument counts and closing commands. The editor can store a sequence of [tokens](basic-02-tokens.en.md) whose arrangement the calculator will reject when executing it.

For Go ERROR, look for `Goto` and `Menu` targets within the current program. Look for `Prog` targets in main memory. Send any called program that exists only on the computer to the same calculator first.

## Dim ERROR and Ma ERROR

Dim ERROR often indicates an out-of-range index or incompatible dimensions. Inspect `Dim List 1`, `Dim Mat A` and the current indices. Ma ERROR concerns a numeric range or domain. Split the expression and stop before division, a logarithm or a root to inspect the argument actually supplied.
