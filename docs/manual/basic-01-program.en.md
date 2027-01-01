# 1. Your first program

Given the circumference of a circle, you can find its diameter by entering the circumference in RUN-MAT and dividing by π. To work through a table of several dozen circles, store the calculation on the calculator and enter just the circumference each time.

## Running a program in PRGM

Open **Tools -> Program Editor**, create a Casio BASIC program named `CIRCLE` and enter the two lines below. Type `->` for the arrow and `/` for division. Select π from the character table.

```basic
"C"?->C
C÷π◢
```

![The Casio BASIC program editor](images/basic.en.png)

Send the program to the calculator, select `CIRCLE` in the PRGM list and press [[key:EXE]]. At the prompt enter `31.416` and press [[key:EXE]]. The diameter is approximately 10 in the same units as the circumference.

The two occurrences of C on the first line play different roles. The C in quotes is a message for the reader. The `?` requests a value and the C after the arrow tells the calculator where to store it. The second line retrieves the value and divides it by π. The `◢` at the end displays the quotient and suspends execution until you press [[key:EXE]]. Here the program has reached its end.

## Keeping intermediate results

To find the area as well, keep the diameter in D. Change the program as follows.

```basic
"C"?->C
C÷π->D
"DIAMETER"
D◢
"AREA"
π×(D÷2)²◢
```

The diameter appears first. Press [[key:EXE]] to see the area. Removing the first `◢` removes the pause for reading the diameter. Removing `->D` changes the calculation itself. The expression for the area would then use the previous value of D.

> [!NOTE]
> Numeric variables are shared by programs and calculation modes. These examples replace C and D. Save any values you need for other work before running them.
