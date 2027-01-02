# Numeric modes and equation solving

When naming a program in PRGM, choose RUN to work with fractions or solve equations. Choose BASE for integer calculations in different number systems. A B appears beside the name of a BASE program. The two kinds of programs have different menus. For example, RUN offers `And` for testing two conditions, while BASE offers `and` for combining individual bits. Selecting `Dec` within BASE still gives integer arithmetic.

The version groups below follow the [model and OS table](basic-models.en.md). **All families** covers the fx-9860G family at 1.11, GII models at 2.04, 2.09 and 2.11, GIII models at 3.20, 3.21 and 3.50, and the fx-FD10 Pro. **GII, GIII and FD** excludes the 1.11 release. Each version number applies to the models listed for that release in the table.

## SolveN

`SolveN(left[=right][,variable][,lower,upper])` for RUN on GII, GIII and FD

Solve an equation numerically over an interval. Omit the right side to find zeros of the left side. The unknown can be A through Z, r or θ and defaults to X. Other variables supply their stored values. Both bounds accept expressions. Specifying them together lets you concentrate the search on the region of interest.

The two calls below find points at height 9 on the same parabola. The first interval spans the vertex and gives -3 and 3. Restricting the second search to the positive side gives 3.

```basic
SolveN(X²=9,X,-5,5)◢
SolveN(X²=9,X,1,5)◢
```

Results go to ListAns, with up to ten solutions displayed at once. To retain the first set, insert `List Ans->List 1` before the second call. This replaces List 1 in the current file. To seek a single root from a starting value, see [Solve](basic-calculus.en.md#section-1).

`No Solution` indicates that the search found no root. If the calculator reports `More solutions may exist.`, try shorter intervals and substitute each candidate into the original equation. Exclude points at which a denominator vanishes. No argument may contain `Solve(`, `d²/dx²(`, `FMin(`, `FMax(` or `Σ(`.

## ab/c

`ab/c` for RUN on all families

Select mixed fractions from FRAC in SET UP. The command takes no arguments and returns no number. In linear input, `⌟` separates the parts of a fraction. The example displays 2 and 1/3, the same value as 7/3.

```basic
ab/c
7⌟3◢
```

A denominator of zero is invalid. Mixing a fraction with a decimal produces a decimal value. The calculator also switches to decimal display if the whole part, numerator, denominator and separators of an intermediate or final result take more than ten positions in total.

## d/c

`d/c` for RUN on all families

Display subsequent fractional results as improper fractions. As with `ab/c`, this setting controls the form of the result. Reduction has its own setting. The example displays 2 and 1/3 as 7/3. Execute `ab/c` to return to mixed fractions.

```basic
d/c
2⌟1⌟3◢
```

## SimplifyAuto

`SimplifyAuto` for RUN on GII, GIII and FD

Reduce fractions automatically. The calculator cancels common factors before displaying the result, so 18/24 appears as 3/4. Both SIMP setup commands take no arguments and return no number.

```basic
SimplifyAuto
18⌟24◢
```

## SimplifyMan

`SimplifyMan` for RUN on GII, GIII and FD

Leave the fraction unreduced so you can inspect its factors. Select real mode first. Both `a+bi` and polar complex mode force automatic reduction even with manual reduction selected. Here you can inspect 18/24 before the last line restores automatic reduction. Real mode remains selected.

```basic
Real
SimplifyMan
18⌟24◢
SimplifyAuto
```

## Simp

`Simp [n]` for RUN programs and interactive calculations on GII, GIII and FD

Choose the Simp conversion command from CALC to reduce the current fraction. Without n, each operation divides both terms by their smallest common prime factor. The calculator shows the factor F and the new fraction. A fraction already in lowest terms comes back unchanged, without F.

For an interactive example, select real mode and manual reduction, evaluate `18⌟24`, then choose Simp. The first step divides by 2 to give 9/12. The next divides by 3 to give 3/4. Enter the original fraction again and supply 6 after Simp to reach 3/4 in one step. A divisor of 5 fails with `Can't Simplify` because it does not divide both terms evenly.

## ImpMultiOn

`ImpMultiOn` for RUN on the fx-9750GIII 3.21 and 3.50 only

Give multiplication written without a sign higher priority. Enter the command from the calculator's PRGM setup menu. The expression `12÷3(1+1)` then evaluates as `12÷(3×(1+1))`, giving 2.

## ImpMultiOff

`ImpMultiOff` for RUN on the fx-9750GIII 3.21 and 3.50 only

Give implicit multiplication the same precedence as explicit multiplication and division. The preceding expression evaluates as `(12÷3)×(1+1)`, giving 8. Both commands take no arguments and return no number. They affect subsequent expressions. For portable code, include multiplication signs and parentheses as described under [operator precedence](basic-03-values.en.md#section-3).

## Integer ranges in BASE

All remaining entries apply to BASE programs on all families. SET UP selects the default number system. Under MENU, d~o specifies the base of one operand, LOG supplies bitwise operations and DISP converts a displayed result. The examples use the calculator's BASE menu notation.

| Command | Digits | Signed range in decimal | Maximum digits |
| --- | --- | --- | --- |
| Bin | 0, 1 | -32768 to 32767 | 16 |
| Oct | 0 through 7 | -2147483648 to 2147483647 | 11 |
| Dec | 0 through 9 | -2147483648 to 2147483647 | 10 |
| Hex | 0 through 9 and A through F | -2147483648 to 2147483647 | 8 |

The calculator discards fractional parts of inputs. Scientific functions are unavailable. A digit outside the selected base, such as 8 in octal, is an error. An intermediate value, result or conversion outside the allowed range causes a calculation error. Check the smaller binary range before converting a large value.

## Dec

`Dec` selects decimal arithmetic. The four base settings have no arguments or return values. They govern subsequent unprefixed input and the display of results. The expression `Dec:10+7◢` displays 17. Negative values carry a minus sign.

## Hex

`Hex` selects hexadecimal arithmetic. The expression `Hex:10+7◢` displays 17, representing decimal 23. Enter digits ten through fifteen using the hexadecimal keys. Their shapes differ from the letters used for variables A through F. The expression `Hex:Neg 1◢` displays eight Fs.

## Bin

`Bin` selects binary arithmetic. The expression `Bin:101+11◢` displays 1000. Negative values appear in 16-bit two's complement. A 16-digit pattern with a leading 1 represents a negative number. For example, 1000000000000000 represents -32768.

## Oct

`Oct` selects octal arithmetic. The expression `Oct:17+1◢` displays 20. Negative values appear as the octal equivalent of their 32-bit two's complement, so -1 appears as 37777777777.

## d

`d digits` reads the following number in decimal. The expression `Hex:d15+1◢` displays 10. The 1 following the plus sign is still hexadecimal.

## h

`h digits` reads one number in hexadecimal. The first term of `Dec:h10+10◢` represents decimal 16, giving a sum of 26.

## b

`b digits` reads one number in binary. The expression `Dec:b1010+1◢` gives 11. The digit 2 in `b102` is invalid even when the default base is decimal.

## o

`o digits` reads one number in octal. The expression `Dec:o20+1◢` gives 17. Use the o prefix from d~o. A leading zero does not supply this prefix.

## Neg

`Neg n` returns the additive inverse of integer n. Binary, octal and hexadecimal results use two's complement. The expression `Dec:Neg 5◢` gives -5. Negating the minimum signed value would exceed the positive range of the same base.

## Not (BASE)

`Not n` complements every bit in integer n. For example, `Dec:Not 5◢` gives -6. Adding 1 to the complemented bits gives the two's complement used by `Neg`. For a truth test, use [Not](basic-logic.en.md#section-4) in RUN.

## and

`a and b` sets each bit for which both operands have a 1. The expression `Bin:1100 and 1010◢` gives 1000. Use this operation to retain only the bits selected by a mask.

## or

`a or b` sets each bit that is 1 in either operand. The expression `Bin:1100 or 1010◢` gives 1110. Existing set bits stay set.

## xor

`a xor b` sets bits where the two operands differ. The expression `Bin:1100 xor 1010◢` gives 110. Applying xor with the same mask a second time recovers the original number.

## xnor

`a xnor b` sets bits where the operands agree, including positions in which both operands have leading zeros. The expression `Bin:1100 xnor 1010◢` gives 1111111111111001, the complement of the full 16-bit xor result.

## DISP Dec

Convert the current result to decimal display. After obtaining 1F in Hex, select Dec from DISP to see 31. All four DISP commands act on the existing result and leave the default input base unchanged.

## DISP Hex

Convert the current result to hexadecimal display. Evaluate 31 in Dec, then select Hex from DISP to see 1F.

## DISP Bin

Convert the current result to binary display. Evaluate 31 in Dec, then select Bin from DISP to see 11111. The result must fit the signed 16-bit range.

## DISP Oct

Convert the current result to octal display. Evaluate 31 in Dec, then select Oct from DISP to see 37.
