# 概率分布

fx-9860GII 2.11、fx-9860GIII 与 fx-9750GIII 3.50 的 PRGM 提供以下分布函数。fx-7400GII 和 fx-7400GIII 不提供这组 DIST 命令。正态分布省略参数时采用标准差 1、均值 0，逆正态默认左尾。标准差与自由度均须为正。

连续分布的 PD 是密度，密度曲线在指定区间下的面积才是概率。离散分布的 PD 直接给出单个取值的概率，CD 包括给定上限这一项。次数和个数用整数，概率用 0 到 1 的小数。对连续分布求有限的分位点时应使用严格介于 0 与 1 之间的概率。

正向计算更新统计变量 p 和答案存储区。逆运算通常更新 xInv，逆正态另有两个结果位置。可对 x、边界或逆运算的概率参数传入列表，一次计算一列结果，存入 ListAns。两个列表应按行配对。下面的例子分别运行。

## NormPD

`NormPD(x[,sd,mean])`

在 x 处计算正态密度。标准正态在 0 处约为 0.398942。标准差必须放在均值之前。

```basic
NormPD(0)◢
```

## NormCD

`NormCD(low,high[,sd,mean])`

返回从下界到上界的正态概率，同时保存标准化后的 zLow 和 zUp。均值两侧一个标准差以内的概率约为 0.682689。

```basic
NormCD(-1,1)◢
```

## InvNormCD

`InvNormCD([tail,]p[,sd,mean])`

L 取左尾上界，R 取右尾下界。C 以均值为中心，分别把下界和上界放入 x1InvN、x2InvN，Ans 只取下界。例中两界约为 -1.96 和 1.96。

```basic
InvNormCD("C",0.95)◢
```

## tPD

`tPD(x,df)`

求自由度 df 的 t 密度。分布关于零对称，x 与其相反数的密度相同。

```basic
tPD(1,10)◢
```

## tCD

`tCD(low,high,df)`

计算区间内的 t 概率，另存 tLow 和 tUp。例中区间关于零对称。

```basic
tCD(-2,2,10)◢
```

## InvTCD

`InvTCD(p,df)`

返回左尾累计概率 p 对应的 t 值。对称性使 0.5 对应的值为零。

```basic
InvTCD(0.5,10)◢
```

## ChiPD

`ChiPD(x,df)`

求卡方密度。取非负横坐标，零点附近的密度与自由度有关。

```basic
ChiPD(2,4)◢
```

## ChiCD

`ChiCD(low,high,df)`

求卡方概率。分布只取非负值，从 0 积到给定上界即可求左尾概率。

```basic
ChiCD(0,4,4)◢
```

## InvChiCD

`InvChiCD(p,df)`

返回卡方累计概率达到 p 的位置。例中用 0.95 求左侧面积为 95% 的点。

```basic
InvChiCD(0.95,4)◢
```

## FPD

`FPD(x,df1,df2)`

求非负 x 处的 F 密度。先传分子自由度，再传分母自由度。调换次序通常会改变分布。

```basic
FPD(1,5,8)◢
```

## FCD

`FCD(low,high,df1,df2)`

返回两个界限之间的 F 概率。示例两组自由度相同，1 左侧的概率是 0.5。

```basic
FCD(0,1,8,8)◢
```

## InvFCD

`InvFCD(p,df1,df2)`

返回指定累计概率的 F 分位点。分子、分母自由度的顺序同 FCD。

```basic
InvFCD(0.5,8,8)◢
```

## BinomialPD

`BinomialPD([x,]n,P)`

n 次独立试验，每次成功概率 P，恰有 x 次成功的概率。x 从 0 到 n。省略 x 会列出各个可能值。例中为 0.375。

```basic
BinomialPD(2,4,0.5)◢
```

## BinomialCD

`BinomialCD([x,]n,P)`

求成功次数至多为 x 的概率。省略 x 得到各个上限的累计概率。例中包含 0、1、2 次，共 0.6875。

```basic
BinomialCD(2,4,0.5)◢
```

## InvBinomialCD

`InvBinomialCD(p,n,P)`

给定累计概率 p，查找二项计数的上限。末尾 P 是每次成功的概率。离散分布中累计值通常会越过目标概率。

```basic
InvBinomialCD(0.6,4,0.5)◢
```

## PoissonPD

`PoissonPD(x,mean)`

给定正的平均事件数，求观察到 x 次的概率。x 为非负整数，零次也是一个可能结果。

```basic
PoissonPD(0,2)◢
```

## PoissonCD

`PoissonCD(x,mean)`

从零次累计到 x 次。均值和上限须指同一个观察时段。例中包含至多 3 次。

```basic
PoissonCD(3,2)◢
```

## InvPoissonCD

`InvPoissonCD(p,mean)`

从目标概率和正均值求泊松计数的分位点。例中查找覆盖至少 90% 的上限。

```basic
InvPoissonCD(0.9,2)◢
```

## GeoPD

`GeoPD(x,P)`

首次成功出现在第 x 次的概率。编号从 1 开始，要求 P 大于 0。例中先失败两次再成功，概率为 0.125。

```basic
GeoPD(3,0.5)◢
```

## GeoCD

`GeoCD(x,P)`

不超过 x 次就获得首次成功的概率。三次机会中至少成功一次的概率是 0.875。

```basic
GeoCD(3,0.5)◢
```

## InvGeoCD

`InvGeoCD(p,P)`

求累计概率 p 对应的试验次数。例中每次成功概率为一半，要覆盖 0.8 的概率需要三次。

```basic
InvGeoCD(0.8,0.5)◢
```

## HypergeoPD

`HypergeoPD(x,n,M,N)`

从 N 项中不放回抽 n 项，总体有 M 个目标，求抽到 x 个目标的概率。n 和 M 均不能超过 N。例中恰有一个目标的概率为 0.6。

```basic
HypergeoPD(1,2,2,5)◢
```

## HypergeoCD

`HypergeoCD(x,n,M,N)`

求同一抽样中至多 x 个目标的概率。x 的可能范围从 max(0,n+M-N) 到 min(n,M)。例中结果为 0.9。

```basic
HypergeoCD(1,2,2,5)◢
```

## InvHypergeoCD

`InvHypergeoCD(p,n,M,N)`

根据不放回抽样的累计概率求目标数的分位点。末尾两项依次是目标总数、总体大小。

```basic
InvHypergeoCD(0.8,2,2,5)◢
```

## DrawDistNorm

`DrawDistNorm low,high[,sd,mean]`

在图形屏幕上绘制正态密度，填充两界之间的区域并将该面积写入 p 与 Ans。界限顺序同 NormCD。

```basic
DrawDistNorm -1,1
```

## DrawDistT

`DrawDistT low,high,df`

绘制 t 密度并填充指定区间，把概率写入 p 和 Ans。自由度为正。

```basic
DrawDistT -2,2,10
```

## DrawDistChi

`DrawDistChi low,high,df`

绘制卡方密度，填充两界之间的区域，将概率写入 p 和 Ans。以零作下界可显示左尾。

```basic
DrawDistChi 0,4,4
```

## DrawDistF

`DrawDistF low,high,df1,df2`

绘制 F 密度并标出指定区间，计算所得面积存入 p 和 Ans。自由度均为正。

```basic
DrawDistF 0,1,8,8
```
