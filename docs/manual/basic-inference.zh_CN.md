# 统计检验与方差分析

本页采用 fx-9860GII 2.11 和 fx-9860GIII 3.50 的 TEST 命令。fx-7400GII、fx-7400GIII 没有这一组命令。方向参数 h 取 -1、0、1，分别指定左侧、双侧、右侧备择假设。以 `OneSampleTTest` 为例，h 为 1 时，检验的是总体均值是否大于假设值。

这些命令将结果写入统计变量。除方差分析外，ListAns 的前两项依次为检验统计量和 p 值。再次计算会取代上一次的结果。使用原始数据时，可选的频数列必须与观测列等长；使用汇总数据时，样本数 n 为正整数，涉及样本标准差的检验每组至少需要两个观测且分母必须非零。

## OneSampleZTest

`OneSampleZTest h,mu0,sigma,mean,n`

已知正的总体标准差 sigma 时检验单个均值。可把 mean,n 换成数据列表和可选频数。例中标准误为 0.5，z 为 1。

```basic
OneSampleZTest 0,20,2,20.5,16
List Ans[1]◢
```

## TwoSampleZTest

`TwoSampleZTest h,sigma1,sigma2,m1,n1,m2,n2`

在已知两组总体标准差时比较独立样本均值。也可以在两个标准差之后给两列观测和各自的频数。差值按第一组减第二组计算。

```basic
TwoSampleZTest 1,2,3,21,16,19,20
List Ans[1]◢
```

## OnePropZTest

`OnePropZTest h,p0,x,n`

用 n 次试验的 x 次成功检验总体比例。要求 0 小于 p0 小于 1，且 x 为 0 至 n 的整数。样本比例也写入结果。

```basic
OnePropZTest 0,0.5,58,100
List Ans[2]◢
```

## TwoPropZTest

`TwoPropZTest h,x1,n1,x2,n2`

比较两组成功比例。成功数均不得超过相应样本量；合并后全成功或全失败会使标准误为零。结果还包括两组比例和合并比例。

```basic
TwoPropZTest 1,58,100,43,100
List Ans[2]◢
```

## OneSampleTTest

`OneSampleTTest h,mu0,mean,sx,n`

用样本标准差 sx 估算标准误，检验均值。也可用 List n 和可选频数代替三个汇总量。例中 t 为 2。

```basic
OneSampleTTest 0,20,21,2,16
List Ans[1]◢
```

## TwoSampleTTest

`TwoSampleTTest h,m1,s1,n1,m2,s2,n2[,pooled]`

比较两个独立样本均值。默认 pooled 为 0，分别估计方差。1 表示合并方差，结果增加合并标准差。也接受两列数据及相应频数。ListAns 第三项为自由度。

```basic
TwoSampleTTest 0,20,2,16,19,3,20,0
List Ans[3]◢
```

## LinRegTTest

`LinRegTTest h,xlist,ylist[,freq]`

对成对观测检验线性回归的斜率。需有不同的 x 值和足够的残差自由度。结果还包括回归系数、残差标准差和相关系数。

```basic
{1,2,3,4,5}->List 1
{2,4,5,9,8}->List 2
LinRegTTest 0,List 1,List 2
List Ans[2]◢
```

## ChiGOFTest

`ChiGOFTest observed,expected,df,contrib`

比较等长的观察频数与正的期望频数。给出正自由度及保存各项贡献的目标列表。该列表会被覆盖。例中四项贡献之和为 1。

```basic
{8,12,9,11}->List 1
{10,10,10,10}->List 2
ChiGOFTest List 1,List 2,3,List 3
Sum List 3◢
```

## ChiTest

`ChiTest observed,expected`

对列联表作独立性检验，第一矩阵存观测频数，第二矩阵接收期望频数。行列合计均须非零，输出会改写第二矩阵。

```basic
[[12,8][8,12]]->Mat A
ChiTest Mat A,Mat B
Mat B◢
```

## TwoSampleFTest

`TwoSampleFTest h,s1,n1,s2,n2`

比较两组方差，传入两组样本标准差和样本数，或两列观测及可选频数。分母方差不可为零。例中方差比为 2.25。

```basic
TwoSampleFTest 0,3,12,2,12
List Ans[1]◢
```

## OneWayANOVA

`OneWayANOVA factor,response`

按因素列中的相同编号把观测分组。两列长度必须相等，且需有组内变异。MatAns 包含因素行和误差行，因素行的第四、五项为 F 和 p。

```basic
{1,1,1,2,2,2}->List 1
{3,4,5,6,5,7}->List 2
OneWayANOVA List 1,List 2
Mat Ans◢
```

## TwoWayANOVA

`TwoWayANOVA factorA,factorB,response`

每行用两个因素编号标出一个观测。三列等长，每个组合安排相同次数的重复观测。MatAns 的行依次对应两个主效应、交互作用及误差。

```basic
{1,1,1,1,2,2,2,2}->List 1
{1,1,2,2,1,1,2,2}->List 2
{3,5,7,8,4,7,9,12}->List 3
TwoWayANOVA List 1,List 2,List 3
Mat Ans◢
```
