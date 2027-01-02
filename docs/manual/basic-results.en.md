# Statistics, finance and equation variables

After a two-variable calculation, the expression `maxX-minX` gives the range of the x coordinates. Insert both names from STAT on the VARS menu. They take no arguments. Editing a source list does not make the expression repeat the calculation. Recalculate after editing the data, and save any value you need later, for example with `maxX->A`, before another calculation replaces it.

## Choosing a variable

| VARS menu | Systems |
| --- | --- |
| X, Y and GRPH under STAT | The fx-9860G 1.11, GII, GIII and fx-FD10 Pro manuals all list the basic descriptive statistics. |
| INPT and RESLT under STAT | These groups appear on the fx-9860GII 2.11, fx-9750GII 2.04, fx-9860GIII and fx-9750GIII 3.21 and 3.50. They are absent from VARS on the fx-9860G 1.11, fx-7400GII, fx-7400GIII and fx-FD10 Pro. |
| TABL, RECR, EQUA and TVM | Available on the fx-9860G 1.11 and the 9860 and 9750 systems above. The fx-7400GII and fx-7400GIII have only TABL of these four groups. The fx-FD10 Pro VARS menu has none of the four. |

Use Comp mode in PRGM. VARS is unavailable in Bin, Oct, Dec and Hex modes. The short label on a key can differ from the name it inserts. For instance, S-Rlt under EQUA inserts `Sim Result`. Even a single letter may refer to different storage locations. Select the F statistic from the test menu to distinguish it from ordinary variable F.

## Ranges of paired observations

Store `{1,2,3}` in List 1 and `{8,4,6}` in List 2, then run `2-Variable List 1,List 2,1`. Each row describes a pair. The calculator finds the extremes of each column independently.

## minX

The smallest observation in STAT's X group. A one-variable calculation also updates it. Here it is 1, paired with y = 8.

## maxX

Largest x in a one- or two-variable calculation. Here it is 3, so `maxX-minX` is 2. A single-variable calculation suffices for the range of one column.

## minY

Smallest y in the paired data, available from Y under STAT. Here it is 4 in the second row. Calculating statistics for the first column alone cannot supply it.

## maxY

Largest y in the paired data. It is 8, giving `maxY-minY` = 4. Pairing the two maxima would produce (3,8), a point absent from the sample.

## Two independent samples

When comparing means, distinguish the spread within each sample from the standard error of the difference. Run `TwoSampleTTest 0,2,1,3,6,2,3,1`. Each group has three observations and the final 1 requests pooled variance. STAT places the sample quantities under INPT and the test results under RESLT, TEST. For list input, the same quantities describe the observations counted with their frequencies.

## n1

Size of the first sample, 3 here. With frequencies, two values counted twice and once also give 3.

## n2

Size of the second sample, 3 here. The samples may differ in size. Both counts enter the pooled variance.

## x̅1

Arithmetic mean of sample 1, here 2. The test subtracts the second mean from the first, giving a difference of -4.

## x̅2

Arithmetic mean of sample 2, here 6. For list input it uses the second sample's own frequency weights.

## sx1

Sample standard deviation of group 1. Divide the sum of squared deviations by `n1-1` and take the square root. At least two observations are needed. Here the result is 1.

## sx2

Sample standard deviation of group 2. Its value is 2 here and the sample variance is 4. Use 2 when specifying the t test from summary data.

## sp

Pooled standard deviation. Take the square root of the average of the two variances weighted by `n1-1` and `n2-1`. Here it is about 1.58114. Omitting the pooling option or specifying 0 leaves sp out of this test's output.

## t

Test statistic for a t test. In the pooled test divide the difference of means by its standard error, `sp` times the square root of `1/n1+1/n2`. Here t is about -3.09839. The standard error must be positive.

## df

Degrees of freedom for a test or interval. The pooled example gives `n1+n2-2` = 4. Estimating the variances separately can give a fractional value.

## F

Variance ratio under TEST following a two-sample F test. `TwoSampleFTest 0,2,8,1,8` gives 4, the square of 2 divided by the square of 1. Both standard deviations must be positive.

## Three Med-Med summary points

Store `{1,2,3,4,5,6,7,8,9}` in List 1 and `{3,9,5,7,11,8,14,12,20}` in List 2. Run `Med-MedLine List 1,List 2,1`. The nine points in order of x form three groups of three. Take the median of each coordinate separately within a group. Read the three summary points from PTS under STAT.

## x1

First group's median x. Here 1, 2 and 3 give x1 = 2.

## y1

First group's median y. The median of 3, 9 and 5 is 5, so the summary point is (2,5) even though the observation at x = 2 has y = 9.

## x2

Middle group's median x. Here it is 5, three units above x1.

## y2

Middle group's median y. The median of 7, 11 and 8 is 8.

## x3

Last group's median x, here 8. The horizontal separation of the outer summary points is 6.

## y3

Last group's median y, here 14. The outer points determine the slope. With distinct x coordinates, `(y3-y1)/(x3-x1)` gives 1.5 in this example.

## Tests and confidence intervals

Under RESLT in STAT, use TEST for hypothesis tests and INTR for confidence intervals. Copy any shared variables before computing a second result for comparison.

## z

Standardized statistic from a Z test. In `OneSampleZTest 0,20,2,20.5,16` the sample mean exceeds the hypothesized value by 0.5, exactly one standard error, so z = 1.

## p

Tail probability for the chosen alternative. The two-sided Z test above gives about 0.31731. Distribution calculations also write p, so save it with `p->P` before checking it with a distribution function.

## p̂

Successes divided by sample size for a one-proportion test. A two-proportion Z test pools the counts. `TwoPropZTest 0,6,10,8,20` gives 14/30. Averaging the two proportions would weight the unequal samples equally.

## p̂1

First sample proportion, 6/10 or 0.6 above. Its success count must lie between zero and the first sample size inclusive.

## p̂2

Second sample proportion, 8/20 or 0.4 above. Subtract it from the first proportion to obtain 0.2. Both sample sizes must be positive.

## χ²

Chi under TEST. A goodness-of-fit test comparing observed counts `{12,8}` with expected counts `{10,10}` gives two contributions of 0.4, hence χ² = 0.8. Expected counts must be positive.

## se

Residual standard error for a linear regression t test. For x = `{1,2,3}` and y = `{1,3,2}`, the residual sum of squares is 1.5 with one degree of freedom, giving about 1.22474. At least three points are needed to estimate it.

## r²

Coefficient of determination. For the preceding linear fit with an intercept, the correlation r is 0.5, giving r² = 0.25. Squaring discards the sign of the association.

## Left

Lower endpoint under INTR in RESLT. Run a one-sample Z interval in STAT with confidence level 0.95, population standard deviation 2, mean 20 and sample size 16. The lower endpoint is about 19.02002.

## Right

Upper endpoint of the same interval, about 20.97998. Its full width, `Right-Left`, is about 1.95996. Computing another interval updates both endpoints.

## Analysis of variance

Try two formulations at two temperatures, with two measurements per combination. List 1 identifies the temperature (A), List 2 the formulation (B) and List 3 the response. This program replaces the three lists and MatAns.

```basic
{1,1,1,1,2,2,2,2}->List 1
{1,1,2,2,1,1,2,2}->List 2
{1,3,3,5,5,7,11,13}->List 3
TwoWayANOVA List 1,List 2,List 3
Mat Ans◢
```

The cell means are 2, 4, 6 and 12. Changing the formulation raises the mean by 2 at low temperature and by 6 at high temperature. The interaction describes the difference between these changes. The first three rows of MatAns give degrees of freedom, sum of squares, mean square, F and p for A, B and their interaction. The last row gives the first three quantities for error. Select the variables below from TEST under RESLT in STAT. A one-way analysis provides only A and error terms. Use equal replication in each cell, with repeated observations to estimate within-cell error.

## Adf

Number of levels of A minus one. The two temperatures give one degree of freedom. Repeated labels count as a single level.

## SSa

Sum of squares for A. Temperature means are 3 and 9, with four observations each and grand mean 6. Thus `4*(3-6)^2+4*(9-6)^2` gives 72.

## MSa

Mean square for A, `SSa/Adf`, here 72. CASIO labels it MSa. Emu98 represents this entry as `MS` in program text. It is also in row 1, column 3 of MatAns.

## Fa

F statistic for A. Divide the temperature mean square 72 by error mean square 2 to get 36. A zero error mean square prevents this ratio test.

## pa

Upper-tail probability at Fa with numerator and denominator degrees of freedom Adf and Edf. Here it is about 0.003883.

## Bdf

Number of levels of B minus one. The two formulations give 1. A one-way analysis omits this term.

## SSb

Sum of squares for B. Averaging over temperatures gives formulation means of 4 and 8. Each differs from the grand mean by 2, giving SSb = 32.

## MSb

Mean square for B, `SSb/Bdf`, here 32. With three levels the divisor would be 2.

## Fb

F statistic for B. Here `MSb/MSe` gives 16. Its denominator uses the same within-cell estimate as Fa.

## pb

Upper-tail probability for the main effect of B. Here the area from 16 to the right under the F distribution with 1 and 4 degrees of freedom is about 0.01613.

## ABdf

Interaction degrees of freedom, `Adf*Bdf`. Two temperatures and two formulations leave one independent interaction contrast.

## SSab

Interaction sum of squares. Subtract both marginal means from each cell mean and add back the grand mean to get 1, -1, -1 and 1. Squaring and weighting by two observations per cell gives 8.

## MSab

Interaction mean square, `SSab/ABdf`. With one interaction degree of freedom, both the sum and mean square equal 8.

## Fab

Interaction F statistic. Dividing 8 by 2 gives 4. It compares variation in the formulation effect across temperatures with variation within cells.

## pab

Upper-tail probability for interaction, about 0.11612 using ABdf and Edf. At the 5% level these data give insufficient evidence of a change in the formulation effect with temperature.

## Edf

Error degrees of freedom. Subtract the number of cells from the observation count, here 8 minus 4 gives 4. A single measurement per cell leaves no within-cell degrees of freedom.

## SSe

Within-cell error sum of squares. Each observation differs from its own cell mean by 1 or -1. The eight squared deviations sum to 8.

## MSe

Error mean square, `SSe/Edf`, here 2, the denominator for all three F statistics. MSe also appears under GRPH in STAT, where it describes the error mean square of a regression fit.

## Financial periods and cash flows

On the compound interest screen in TVM, set up a two-year deposit. Pay in 1000 today and 100 at the end of each month, with a 6% annual rate compounded monthly. From the depositor's point of view, deposits are negative and the final withdrawal is positive. Solve for FV, then recall the values in a program through TVM on the VARS menu.

## P/Y

Payments per year. Monthly deposits give 12. Quarterly deposits would give 4 and eight payments in two years. Insert the complete name from TVM.

## C/Y

Compounding periods per year. Here 12 gives a monthly rate of 0.5%. When payments change to quarterly but interest still compounds monthly, keep C/Y at 12. Use positive frequencies for both settings.

## n (TVM)

Total number of payment periods, here `2*12` = 24. Select n under TVM. The n under STAT counts observations.

## I%

Annual interest rate as a percentage. The value is 6 here. When both frequencies equal 12, the rate per period as a fraction is `I%/1200`.

## PV

Present value at the start. Paying 1000 today gives -1000. The first month-end deposit belongs to PMT.

## PMT

Equal cash flow per period, here -100. Use zero for a single initial deposit. The payment timing setting determines whether each payment occurs at the beginning or end.

## FV

Future value at maturity. The example gives approximately 3670.36 including the last deposit. Solve again after changing the payment timing.

## Equation coefficients and solutions

Enter the coefficients and solve in EQUA, then recall a matrix from EQUA on the VARS menu. Each recall writes MatAns. Save a copy in a named matrix before the next recall if needed. Missing coefficients or a missing solution cause an error when the corresponding data are requested. Recall linear coefficients and solutions in separate steps as the calculator cannot recall both at once.

## Sim Coef

S-Cof recalls coefficients for a linear system with two to six unknowns. Enter `x+y=3` and `x-y=1`. The rows are `1,1,3` and `1,-1,1`, including the right-hand constants in the final column.

## Sim Result

S-Rlt recalls the solution matrix of a linear system. Here x = 2 and y = 1. A system reported as inconsistent provides no solution vector to recall.

## Ply Coef

P-Cof recalls the coefficient matrix of a quadratic or cubic. Coefficients follow descending powers, retaining zeros for missing terms. For `x^2-4=0` they are `1,0,-4`.

## Ply Result

P-Rlt recalls the roots of a quadratic or cubic as a matrix. The example has roots 2 and -2. Substituting each root into the polynomial should give zero in both cases.
