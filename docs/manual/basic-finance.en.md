# Financial functions and dates

The following TVM operations are available in programs on the fx-9860GII 2.11 and fx-9860GIII and fx-9750GIII 3.50. The fx-7400GII and fx-7400GIII lack this group. The examples illustrate parameter order and signs. Rate i is a percentage, so 5 denotes five percent. Use opposite signs for incoming and outgoing cash flows.

PV is present value, FV future value, PMT payment per period and n the number of periods. For compound calculations py and cy give payments and compounding periods per year, respectively. Both must be positive and both default to 12 when omitted together. Compound functions update financial variables with inputs and results. The other financial functions leave those variables alone. Settings persist and have no numeric return value.

Amortization functions share `first,last,i,PV,PMT,py,cy`. The first two values are payment numbers starting at 1 in increasing or equal order. Dates use month, day and four-digit year, in the range January 1, 1901 to December 31, 2099. Invalid dates, zero denominators and inconsistent parameters can cause Ma ERROR.

## DateMode365

`DateMode365`

Use calendar dates and a 365-day year for simple interest. January 1 to February 1 spans 31 days here.

```basic
DateMode365:Days_Prd(1,1,2024,2,1,2024)◢
```

## DateMode360

`DateMode360`

Use a 360-day year with corresponding month-end adjustments. The same dates now give 30 days.

```basic
DateMode360:Days_Prd(1,1,2024,2,1,2024)◢
```

## PmtBgn

`PmtBgn`

Place recurring payments at the start of each period, earning one more period of interest than end payments.

```basic
PmtBgn:Cmpd_FV(2,5,0,-10,1,1)◢
```

## PmtEnd

`PmtEnd`

Place payments at the end of each period. The last one earns no interest in this example, giving 20.5.

```basic
PmtEnd:Cmpd_FV(2,5,0,-10,1,1)◢
```

## PeriodsAnnual

`PeriodsAnnual`

Select annual bond coupons. This setting does not replace cy in compound functions.

```basic
PeriodsAnnual
```

## PeriodsSemi

`PeriodsSemi`

Select semiannual bond coupons for subsequent price and yield calculations.

```basic
PeriodsSemi
```

## Smpl_SI

`Smpl_SI(days,i,PV)`

Return simple interest from days, annual rate and principal. The day basis governs conversion of days to a year. The interest is 5 here.

```basic
DateMode365:Smpl_SI(365,5,-100)◢
```

## Smpl_SFV

`Smpl_SFV(days,i,PV)`

Return principal plus simple interest. With the same term and rate this gives 105.

```basic
DateMode365:Smpl_SFV(365,5,-100)◢
```

## Cmpd_n

`Cmpd_n(i,PV,PMT,FV[,py,cy])`

Return the number of periods required to reach FV. The specified flows must admit that target. Here two periods are required without interim payments.

```basic
Cmpd_n(10,-100,0,121,1,1)◢
```

## Cmpd_I%

`Cmpd_I%(n,PV,PMT,FV[,py,cy])`

Solve for the annual percentage rate. Cash flows that fail to determine a rate may prevent convergence. This example returns 10.

```basic
Cmpd_I%(2,-100,0,121,1,1)◢
```

## Cmpd_PV

`Cmpd_PV(n,i,PMT,FV[,py,cy])`

Discount later flows to a present value. The final receipt of 121 corresponds to an initial outflow of 100, giving a negative result.

```basic
Cmpd_PV(2,10,0,121,1,1)◢
```

## Cmpd_PMT

`Cmpd_PMT(n,i,PV,FV[,py,cy])`

Return a level periodic payment for a positive term. Payment timing affects the result when the rate is nonzero.

```basic
PmtEnd:Cmpd_PMT(12,6,1000,0,12,12)◢
```

## Cmpd_FV

`Cmpd_FV(n,i,PV,PMT[,py,cy])`

Return future value at the given payment and compounding frequencies. Annual compounding turns 100 into 121 in two years here.

```basic
Cmpd_FV(2,10,-100,0,1,1)◢
```

## Cash_NPV

`Cash_NPV(i,flows)`

Discount flows at the periodic rate and sum them. The first element occurs at time zero without discounting. The sum here is zero.

```basic
{-100,110}->List 1:Cash_NPV(10,List 1)◢
```

## Cash_IRR

`Cash_IRR(flows)`

Return a percentage rate giving zero net present value. Include flows of both signs. Multiple sign changes can give multiple roots or prevent convergence. Here the result is 10.

```basic
{-100,110}->List 1:Cash_IRR(List 1)◢
```

## Cash_PBP

`Cash_PBP(i,flows)`

Return the discounted payback period. Later receipts must suffice to offset the initial outflow for payback to occur.

```basic
{-100,60,70}->List 1:Cash_PBP(5,List 1)◢
```

## Cash_NFV

`Cash_NFV(i,flows)`

Return net future value at the final period. The list represents equally spaced flows.

```basic
{-100,120}->List 1:Cash_NFV(10,List 1)◢
```

## Amt_BAL

`Amt_BAL(first,last,i,PV,PMT,py,cy)`

Return the remaining principal after payment last. Here the balance is measured after payment six.

```basic
PmtEnd:Amt_BAL(1,6,6,1000,-90,12,12)◢
```

## Amt_INT

`Amt_INT(first,last,i,PV,PMT,py,cy)`

Return the interest component of payment first. Use identical payment numbers to examine one period.

```basic
PmtEnd:Amt_INT(1,1,6,1000,-90,12,12)◢
```

## Amt_PRN

`Amt_PRN(first,last,i,PV,PMT,py,cy)`

Return the principal component of payment first. Its sum with interest equals the payment for that period.

```basic
PmtEnd:Amt_PRN(1,1,6,1000,-90,12,12)◢
```

## Amt_ΣINT

`Amt_ΣINT(first,last,i,PV,PMT,py,cy)`

Return total interest across the inclusive interval, here the first six payments.

```basic
PmtEnd:Amt_ΣINT(1,6,6,1000,-90,12,12)◢
```

## Amt_ΣPRN

`Amt_ΣPRN(first,last,i,PV,PMT,py,cy)`

Return total principal across all payments from first through last inclusive.

```basic
PmtEnd:Amt_ΣPRN(1,6,6,1000,-90,12,12)◢
```

## Cnvt_EFF

`Cnvt_EFF(n,i)`

Convert a nominal annual rate to an effective rate for n positive compounding periods per year. They coincide for one period per year.

```basic
Cnvt_EFF(12,6)◢
```

## Cnvt_APR

`Cnvt_APR(n,i)`

Convert an effective annual rate to a nominal rate. The number of compounding periods must be nonzero.

```basic
Cnvt_APR(12,6)◢
```

## Cost

`Cost(price,margin)`

Return cost from price and a margin expressed relative to price. A price of 100 at 20 percent margin gives 80.

```basic
Cost(100,20)◢
```

## Sell

`Sell(cost,margin)`

Return the selling price for a cost and margin. A margin of 100 percent makes the denominator zero.

```basic
Sell(80,20)◢
```

## Margin

`Margin(cost,price)`

Return margin as a percentage of selling price. The selling price must be nonzero.

```basic
Margin(80,100)◢
```

## Days_Prd

`Days_Prd(m1,d1,y1,m2,d2,y2)`

Return days between dates under the selected basis. The leap day makes this interval two calendar days.

```basic
DateMode365:Days_Prd(2,28,2024,3,1,2024)◢
```

## Bond_PRC

`Bond_PRC(m1,d1,y1,m2,d2,y2,RDV,CPN,YLD)`

Pass settlement date, later maturity date, redemption value, coupon rate and yield. Return a list of price, accrued interest and cost.

```basic
DateMode365:PeriodsAnnual
Bond_PRC(1,1,2025,1,1,2030,100,5,4)◢
```

## Bond_YLD

`Bond_YLD(m1,d1,y1,m2,d2,y2,RDV,CPN,PRC)`

Solve for yield from the bond price. Match the two dates, day basis and coupon frequency to those used in pricing. Enter the purchase as an outflow.

```basic
DateMode365:PeriodsAnnual
Bond_YLD(1,1,2025,1,1,2030,100,5,-100)◢
```
