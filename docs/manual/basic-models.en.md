# 9. Models, system versions and portability

Three properties matter when moving a program. The destination needs the command vocabulary and the storage areas addressed by those commands. Even when both are present, settings such as angle unit, active list file and implicit multiplication priority can differ. A short numerical expression can be more sensitive to these differences than a long loop.

## Identifying the target system

Read the OS version in SYSTEM. A single CASIO guide can cover several releases. The fx-9750GII material in the GII 2.11 volume, for example, describes version 2.04. Version numbers in this table identify the software covered by each volume.

| Software guide | Models and versions | Consequences for programs |
| --- | --- | --- |
| fx-9860G Series 1.11 | fx-9860G family including SD and Slim | Chapter 8 covers structured control, lists, matrices, graphics and communications. Use quoted text for fixed labels. The command list lacks the later Str family and Menu. |
| fx-9860GII 2.11 | fx-9860GII and SD 2.11, GII s and AU PLUS 2.09 | Chapter 2 covers vectors. Chapter 8 includes strings, menus, distributions, tests and financial calculations. |
| fx-9860GII 2.11 | fx-9750GII and fx-7400GII 2.04 | Both use linear input and lack vectors. The 9750GII supports matrices. The 7400GII lacks matrices, dynamic graphs and recursion tables. |
| fx-9860GIII 3.21 / 3.50 | fx-9860GIII and fx-9750GIII 3.21 / 3.50 | Both support matrices and vectors. The 9750GIII has the Imp Multi option. PRGM still uses linear notation. |
| fx-9860GIII 3.50 | fx-7400GIII 3.20 | Lists, function tables and statistical graphs remain available. Matrices, vectors, dynamic graphs, recursion tables and the DIST, TEST and TVM groups documented here are absent. |
| fx-FD10 Pro | fx-FD10 Pro | Chapter 6 covers programming, including cell-by-cell data input and a prompt that displays the old value. Consult the model's own keypad chart for Getkey codes. |

**Versions and first availability.** A command may occur in several editions. The version on a reference page identifies the system used for that description. To check an earlier release, look up both the command and the model footnotes in its PRGM command list.

## Adapting to differences

A machine with vector support can take a dot product using `DotP`. To include the fx-9750GII 2.04, use two lists of equal length. Multiplication produces elementwise products and `Sum` adds them. Both versions below give 11.

```basic
[[3,4]]->Vct A
[[1,2]]->Vct B
DotP(Vct A,Vct B)◢
```

```basic
{3,4}->List 1
{1,2}->List 2
Sum (List 1×List 2)◢
```

The second version consumes two columns in the current list file. Reserve different columns if the original program uses these for statistical plots. A menu can likewise be replaced by numeric input and `If` on version 1.11. Distribute a program using the destination's vocabulary instead of leaving unknown commands inside unused branches.

## When identical expressions give different answers

On an fx-9750GIII, run these expressions with both Imp Multi settings. The first gives 1 with On and 9 with Off. The next two specify the denominator and grouping explicitly, giving 1 and 9 under either setting. See [Data and expressions](basic-03-values.en.md#section-3) for the full precedence table.

```basic
6÷2(1+2)◢
6÷(2×(1+2))◢
(6÷2)×(1+2)◢
```

The source editions are CASIO’s English fx-9860G Series Software Version 1.11 User’s Guide, chapters 2, 3, 5 and 8, the fx-9860GII Software User’s Guide 2.11 and fx-9860GIII Software User’s Guide 3.21 and 3.50, chapters 1 through 3, 5 through 8 and the error tables, and the fx-FD10 Pro User’s Guide, chapters 3, 4 and 6. Each Command Reference explains programming statements. The PRGM Mode Command List also includes calculation and setup operations available in programs.
