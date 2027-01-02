# 2. From circumference to area

The prompt `C?` leaves a new operator guessing whether to enter a circumference or a diameter. There is a second ambiguity. A reading in millimetres looks much like one in centimetres to a calculator. Let us accept a circumference in millimetres and report an area in square centimetres.

## Choosing variables from the formula

Use C for the original reading, D for the diameter in centimetres and A for the area. There are ten millimetres in a centimetre. Divide C by ten and then by π. Parentheses put both factors in the denominator.

```basic
"C MM"?->C
C÷(10×π)->D
π×(D÷2)²->A
D◢
A◢
```

Enter `20×π` at the prompt. An expression is a valid reading. The diameter should be 2 cm and the area about 3.14159 cm². What if the diameter were ten times too large? The square in the area formula would magnify that error to a factor of one hundred.

There is no need to give `D÷2` a name if the radius is used only once. D, in contrast, occurs in both the calculation and the report. Storing A on line three leaves D intact. Interchanging the last two lines changes the order of the report without changing either value.

## Checking a known case

A case with simple intermediate values makes a useful check before measuring a real part. For a circumference of 100 mm the diameter should be slightly over 3 cm and the area between 7 and 8 cm².

| C (mm) | D (cm) | A (cm²) |
| --- | --- | --- |
| 10π | 1 | 0.785398 |
| 20π | 2 | 3.141593 |
| 100 | 3.183099 | 7.957747 |

The table rounds the results to six decimal places. Reusing D directly avoids the loss of precision that can occur when a displayed value is copied back into a calculation.

Run the program again with `-100`. The diameter is negative, yet the area is positive. Looking only at the final answer would let that mistake pass unnoticed.
