# Statistical tests and analysis of variance

This page uses the TEST commands of the fx-9860GII 2.11 and fx-9860GIII 3.50. They are absent on the fx-7400GII and fx-7400GIII. Direction h is -1, 0 or 1 for a left-sided, two-sided or right-sided alternative. In `OneSampleTTest`, for instance, h equal to 1 tests for a population mean above the hypothesized value.

The commands write statistical variables. Except for ANOVA, the first two elements of ListAns hold the test statistic and p-value. A new calculation replaces the preceding results. Optional frequencies for raw observations must align with the data. With summary input n must be a positive integer. Tests involving sample standard deviation require at least two observations per group and a nonzero denominator.

## OneSampleZTest

`OneSampleZTest h,mu0,sigma,mean,n`

Test one mean with known positive population standard deviation sigma. A data list and optional frequency replace mean,n for raw input. Standard error is 0.5 and z is 1 here.

```basic
OneSampleZTest 0,20,2,20.5,16
List Ans[1]◢
```

## TwoSampleZTest

`TwoSampleZTest h,sigma1,sigma2,m1,n1,m2,n2`

Compare independent means with two known population deviations. Alternatively follow the deviations with two observation lists and optional frequencies. Differences use group one minus group two.

```basic
TwoSampleZTest 1,2,3,21,16,19,20
List Ans[1]◢
```

## OnePropZTest

`OnePropZTest h,p0,x,n`

Test a population proportion using x successes in n trials. Require p0 strictly between zero and one and integer x from zero through n. The sample proportion is included in the results.

```basic
OnePropZTest 0,0.5,58,100
List Ans[2]◢
```

## TwoPropZTest

`TwoPropZTest h,x1,n1,x2,n2`

Compare proportions. Each success count must fit its sample size. All successes or all failures give zero standard error. Results include both sample proportions and their pooled estimate.

```basic
TwoPropZTest 1,58,100,43,100
List Ans[2]◢
```

## OneSampleTTest

`OneSampleTTest h,mu0,mean,sx,n`

Test a mean using sample deviation sx to estimate the standard error. A data list and optional frequencies may replace the three summaries. Here t is 2.

```basic
OneSampleTTest 0,20,21,2,16
List Ans[1]◢
```

## TwoSampleTTest

`TwoSampleTTest h,m1,s1,n1,m2,s2,n2[,pooled]`

Compare two independent means. The default pooled flag 0 uses separate variances. Flag 1 pools variances and includes the pooled deviation in the output. Two data lists with frequencies are also accepted. ListAns element three holds degrees of freedom.

```basic
TwoSampleTTest 0,20,2,16,19,3,20,0
List Ans[3]◢
```

## LinRegTTest

`LinRegTTest h,xlist,ylist[,freq]`

Test the linear regression slope of paired observations. Distinct x values and residual degrees of freedom are required. Results include coefficients, residual deviation and correlation.

```basic
{1,2,3,4,5}->List 1
{2,4,5,9,8}->List 2
LinRegTTest 0,List 1,List 2
List Ans[2]◢
```

## ChiGOFTest

`ChiGOFTest observed,expected,df,contrib`

Compare observed counts with equally many positive expected counts. Supply positive degrees of freedom and a destination list for individual contributions. That list is overwritten. Here the contributions sum to 1.

```basic
{8,12,9,11}->List 1
{10,10,10,10}->List 2
ChiGOFTest List 1,List 2,3,List 3
Sum List 3◢
```

## ChiTest

`ChiTest observed,expected`

Test independence in a contingency table. The first matrix holds observed counts and the second receives expected counts. Each row and column total must be nonzero. The second matrix is overwritten.

```basic
[[12,8][8,12]]->Mat A
ChiTest Mat A,Mat B
Mat B◢
```

## TwoSampleFTest

`TwoSampleFTest h,s1,n1,s2,n2`

Compare variances using two deviations and sample sizes or two observation lists with optional frequencies. Denominator variance must be nonzero. The example ratio is 2.25.

```basic
TwoSampleFTest 0,3,12,2,12
List Ans[1]◢
```

## OneWayANOVA

`OneWayANOVA factor,response`

Group responses by matching factor codes. Both lists must align and there must be within-group variation. MatAns contains factor and error rows. The fourth and fifth entries of the factor row give F and p.

```basic
{1,1,1,2,2,2}->List 1
{3,4,5,6,5,7}->List 2
OneWayANOVA List 1,List 2
Mat Ans◢
```

## TwoWayANOVA

`TwoWayANOVA factorA,factorB,response`

Identify each response by two factor codes. Align the three lists and provide equal replication for each combination. MatAns contains the two main effects, interaction and error in that order.

```basic
{1,1,1,1,2,2,2,2}->List 1
{1,1,2,2,1,1,2,2}->List 2
{3,5,7,8,4,7,9,12}->List 3
TwoWayANOVA List 1,List 2,List 3
Mat Ans◢
```
