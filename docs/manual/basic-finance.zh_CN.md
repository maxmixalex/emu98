# 财务计算和日期

fx-9860GII 2.11、fx-9860GIII 和 fx-9750GIII 3.50 可以在程序中使用以下 TVM 运算。fx-7400GII、fx-7400GIII 没有这组命令。以下数值是说明参数顺序和符号的计算例。利率 i 以百分数表示，5 代表 5%。现金流入与流出取相反的符号。

PV 是现值，FV 是终值，PMT 是每期付款额，n 表示期数。复利函数的 py、cy 依次为每年付款次数和每年计息次数，必须为正。两项一起省略时均为 12。复利函数会把实参和结果写入对应的财务变量。其他财务函数不做这些赋值。设置命令会影响后续计算，且不返回数值。

摊还函数共用参数 `first,last,i,PV,PMT,py,cy`。前两项是从 1 开始的期号，前者不大于后者。日期均按月、日、四位年份输入，日期计算范围为 1901 年 1 月 1 日至 2099 年 12 月 31 日。无效日期、除零或互相矛盾的参数可能导致 Ma ERROR。

## DateMode365

`DateMode365`

按实际日历计算日数，单利按一年 365 日折算。例中 1 月 1 日至 2 月 1 日相隔 31 日。

```basic
DateMode365:Days_Prd(1,1,2024,2,1,2024)◢
```

## DateMode360

`DateMode360`

采用每年 360 日的日期约定，月末日期按此模式调整。同样两个日期的结果为 30 日。

```basic
DateMode360:Days_Prd(1,1,2024,2,1,2024)◢
```

## PmtBgn

`PmtBgn`

把每期付款放在期初。与期末相比，每笔付款多计一期利息。

```basic
PmtBgn:Cmpd_FV(2,5,0,-10,1,1)◢
```

## PmtEnd

`PmtEnd`

把每期付款放在期末。例中最后一笔付款不再计息，终值为 20.5。

```basic
PmtEnd:Cmpd_FV(2,5,0,-10,1,1)◢
```

## PeriodsAnnual

`PeriodsAnnual`

指定债券每年付息一次。不改变复利函数的 cy 参数。

```basic
PeriodsAnnual
```

## PeriodsSemi

`PeriodsSemi`

指定债券每半年付息一次。后续定价与收益率计算使用该频率。

```basic
PeriodsSemi
```

## Smpl_SI

`Smpl_SI(days,i,PV)`

由天数、年利率和本金返回单利。天数和年化利率须采用一致的日数约定。例中利息为 5。

```basic
DateMode365:Smpl_SI(365,5,-100)◢
```

## Smpl_SFV

`Smpl_SFV(days,i,PV)`

返回本金与单利合计。相同的天数和利率下，本例结果为 105。

```basic
DateMode365:Smpl_SFV(365,5,-100)◢
```

## Cmpd_n

`Cmpd_n(i,PV,PMT,FV[,py,cy])`

求达到终值所需的期数。目标须能由给定的现金流达到。例中无中间付款，共两期。

```basic
Cmpd_n(10,-100,0,121,1,1)◢
```

## Cmpd_I%

`Cmpd_I%(n,PV,PMT,FV[,py,cy])`

反求年利率，结果以百分数表示。若现金流不能确定利率，迭代可能不收敛。例中返回 10。

```basic
Cmpd_I%(2,-100,0,121,1,1)◢
```

## Cmpd_PV

`Cmpd_PV(n,i,PMT,FV[,py,cy])`

把未来收付款折算为现值。若期末收入 121，例中初始支出为 100，结果带负号。

```basic
Cmpd_PV(2,10,0,121,1,1)◢
```

## Cmpd_PMT

`Cmpd_PMT(n,i,PV,FV[,py,cy])`

求固定的每期付款额。期数须为正；期初、期末设置会影响有利息时的结果。

```basic
PmtEnd:Cmpd_PMT(12,6,1000,0,12,12)◢
```

## Cmpd_FV

`Cmpd_FV(n,i,PV,PMT[,py,cy])`

按指定计息和付款频率求终值。每年复利一次，100 经过两年得到 121。

```basic
Cmpd_FV(2,10,-100,0,1,1)◢
```

## Cash_NPV

`Cash_NPV(i,flows)`

按每期利率把现金流折现并求和。列表第一项在时刻零，不折现。例中现值合计为 0。

```basic
{-100,110}->List 1:Cash_NPV(10,List 1)◢
```

## Cash_IRR

`Cash_IRR(flows)`

求净现值为零的百分比利率。列表应有符号相反的流量。多次变号时可能有多个解，也可能无法收敛。例中为 10。

```basic
{-100,110}->List 1:Cash_IRR(List 1)◢
```

## Cash_PBP

`Cash_PBP(i,flows)`

求按给定利率折现的回收期。负的初始流量之后需要足够的正流量才能达到收支平衡。

```basic
{-100,60,70}->List 1:Cash_PBP(5,List 1)◢
```

## Cash_NFV

`Cash_NFV(i,flows)`

将所有现金流折算到最后一期求净终值。列表各项的时间间隔必须一致。

```basic
{-100,120}->List 1:Cash_NFV(10,List 1)◢
```

## Amt_BAL

`Amt_BAL(first,last,i,PV,PMT,py,cy)`

返回付完 last 期后的剩余本金。例中查询第 6 次还款后的余额。

```basic
PmtEnd:Amt_BAL(1,6,6,1000,-90,12,12)◢
```

## Amt_INT

`Amt_INT(first,last,i,PV,PMT,py,cy)`

返回 first 期付款中的利息部分。查询单期时把两个期号写成相同数值。

```basic
PmtEnd:Amt_INT(1,1,6,1000,-90,12,12)◢
```

## Amt_PRN

`Amt_PRN(first,last,i,PV,PMT,py,cy)`

返回 first 期付款中的本金部分。该期本金与利息相加等于这一期的付款额。

```basic
PmtEnd:Amt_PRN(1,1,6,1000,-90,12,12)◢
```

## Amt_ΣINT

`Amt_ΣINT(first,last,i,PV,PMT,py,cy)`

返回指定各期的利息合计，包含两个端点。例中累计前六期。

```basic
PmtEnd:Amt_ΣINT(1,6,6,1000,-90,12,12)◢
```

## Amt_ΣPRN

`Amt_ΣPRN(first,last,i,PV,PMT,py,cy)`

返回指定各期的本金合计，起止期均计入。

```basic
PmtEnd:Amt_ΣPRN(1,6,6,1000,-90,12,12)◢
```

## Cnvt_EFF

`Cnvt_EFF(n,i)`

按每年 n 次计息将名义年利率换成实际年利率。n 为正数。每年一次时两率相同。

```basic
Cnvt_EFF(12,6)◢
```

## Cnvt_APR

`Cnvt_APR(n,i)`

给定实际年利率和每年计息次数，返回等效的名义年利率。次数不可为零。

```basic
Cnvt_APR(12,6)◢
```

## Cost

`Cost(price,margin)`

按售价与毛利率求成本，毛利率以售价为分母。售价 100、毛利率 20% 时成本为 80。

```basic
Cost(100,20)◢
```

## Sell

`Sell(cost,margin)`

按成本与毛利率求售价。毛利率等于 100% 会使分母为零。

```basic
Sell(80,20)◢
```

## Margin

`Margin(cost,price)`

返回相对售价计算的百分比毛利率。售价不得为零。

```basic
Margin(80,100)◢
```

## Days_Prd

`Days_Prd(m1,d1,y1,m2,d2,y2)`

求两个日期间的天数，使用当前日期模式。按实际日历，2024 年 2 月 28 日至 3 月 1 日相隔两天。

```basic
DateMode365:Days_Prd(2,28,2024,3,1,2024)◢
```

## Bond_PRC

`Bond_PRC(m1,d1,y1,m2,d2,y2,RDV,CPN,YLD)`

依次传入结算日、到期日、赎回值、票面利率和收益率，返回价格、应计利息与成本组成的列表。到期日须晚于结算日。

```basic
DateMode365:PeriodsAnnual
Bond_PRC(1,1,2025,1,1,2030,100,5,4)◢
```

## Bond_YLD

`Bond_YLD(m1,d1,y1,m2,d2,y2,RDV,CPN,PRC)`

根据债券价格反求收益率。结算日、到期日、计日方式及付息频率应与定价时一致，价格的符号按购买支出处理。

```basic
DateMode365:PeriodsAnnual
Bond_YLD(1,1,2025,1,1,2030,100,5,-100)◢
```
