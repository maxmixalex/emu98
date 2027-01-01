# 数值函数与显示设置

数值函数按实数模式说明。超出定义域或计算器数值范围会引发计算错误。显示设置在程序结束后仍有效。

## Abs

`Abs x`　函数或运算符　fx-9860GII / fx-9860GIII

返回实数的绝对值。需要一个数值表达式。例中结果为 3。

```basic
Abs (-3)◢
```

## Int

`Int x`　函数或运算符　fx-9860GII / fx-9860GIII

向零截断一个实数。负数的结果不一定等于向下取整。例中为 -3。

```basic
Int (-3.2)◢
```

## Intg

`Intg x`　函数或运算符　fx-9860GII / fx-9860GIII

返回不大于实数 x 的最大整数。例中为 -4。

```basic
Intg (-3.2)◢
```

## Frac

`Frac x`　函数或运算符　fx-9860GII / fx-9860GIII

取实数去掉整数部分后的余量，等于 x 减去 Int x。负值保留负号。

```basic
Frac (-3.2)◢
```

## RndFix

`RndFix(x,n)`　函数或运算符　fx-9860GII / fx-9860GIII

返回将 x 舍入到指定小数位后的值。n 指定精度。舍入后的数会直接参与下一步计算。

```basic
3*RndFix(2/3,2)◢
```

## GCD

`GCD(a,b)`　函数或运算符　fx-9860GII / fx-9860GIII

返回两个整数的最大公约数。不能用小数代替整数。例中为 15。

```basic
GCD(45,60)◢
```

## LCM

`LCM(a,b)`　函数或运算符　fx-9860GII / fx-9860GIII

返回两个整数的最小公倍数。结果也必须在允许的范围内。例中为 180。

```basic
LCM(45,60)◢
```

## MOD

`MOD(a,b)`　函数或运算符　fx-9860GII / fx-9860GIII

返回整数除法的余数。除数 b 不能是 0。例中为 2。

```basic
MOD(17,5)◢
```

## `!`

`n!`　函数或运算符　fx-9860GII / fx-9860GIII

计算非负整数的阶乘，0 的阶乘为 1。负整数无效，过大时溢出。

```basic
5!◢
```

## log

`log x`　函数或运算符　fx-9860GII / fx-9860GIII

返回正实数 x 的常用对数。0 没有对数。

```basic
log 1000◢
```

## ln

`ln x`　函数或运算符　fx-9860GII / fx-9860GIII

返回正实数的自然对数。实数模式下不能取负数或 0。

```basic
ln 1◢
```

## logab

`logab(base,x)`　函数或运算符　fx-9860GII / fx-9860GIII

返回以 base 为底的对数。base 必须为正且不等于 1，x 必须为正。

```basic
logab(2,8)◢
```

## Ran#

`Ran# [a]`　函数或运算符　fx-9860GII / fx-9860GIII

返回一个伪随机数。可选序列号 1 到 9 选择一个序列，参数 0 用于初始化。读取会推进生成器状态。

```basic
Ran# 1◢
```

## RanList#

`RanList#(n[,a])`　函数或运算符　fx-9860GII / fx-9860GIII

返回含 n 个伪随机数的列表。n 须为正整数，受列表容量限制。可指定序列号。调用推进随机数序列。

```basic
RanList#(4)◢
```

## RanInt#

`RanInt#(a,b[,n])`　函数或运算符　fx-9860GII / fx-9860GIII

在整数区间 a 到 b 上取样，包含端点。下限不得高于上限。省略 n 返回一个数，否则返回 n 项列表。推进随机数状态。

```basic
RanInt#(1,6,3)◢
```

## RanNorm#

`RanNorm#(sigma,mu[,n])`　函数或运算符　fx-9860GII / fx-9860GIII

从指定正态分布抽样。先给正标准差，再给均值。正整数 n 指定列表长度，省略时返回单个样本。推进随机数状态。

```basic
RanNorm#(1,0,4)◢
```

## RanBin#

`RanBin#(trials,p[,n])`　函数或运算符　fx-9860GII / fx-9860GIII

从二项分布抽样。试验次数为正整数，成功概率 p 在 0 到 1 之间。带 n 返回 n 项列表，否则返回单个计数。推进随机数状态。

```basic
RanBin#(10,0.5,4)◢
```

## Fix

`Fix n`　命令，无返回值　fx-9860GII / fx-9860GIII

按指定小数位数显示常规结果。n 是 0 到 9 的整数。显示舍入不改变变量中的计算精度。

```basic
Fix 2:2/3◢Norm 1
```

## Sci

`Sci n`　命令，无返回值　fx-9860GII / fx-9860GIII

使用科学记数法。整数 1 到 9 指定有效数字位数，0 表示 10 位。

```basic
Sci 3:12345◢Norm 1
```

## Norm

`Norm n`　命令，无返回值　fx-9860GII / fx-9860GIII

恢复常规显示。参数为 1 或 2，决定小数切换到指数形式的界限。

```basic
Norm 2:0.001◢
```

## Deg

`Deg`　命令，无返回值　fx-9860GII / fx-9860GIII

把当前角度单位改为度。不接收参数。直角的数值为 90，旋转一周是其四倍。

```basic
Deg:sin 90◢
```

## Rad

`Rad`　命令，无返回值　fx-9860GII / fx-9860GIII

把当前角度单位改为弧度。不接收参数。直角的数值为 (π/2)，旋转一周是其四倍。

```basic
Rad:sin (π/2)◢
```

## Gra

`Gra`　命令，无返回值　fx-9860GII / fx-9860GIII

把当前角度单位改为百分度。不接收参数。直角的数值为 100，旋转一周是其四倍。

```basic
Gra:sin 100◢
```

## sin

`sin x`　函数或运算符　fx-9860GII / fx-9860GIII

按当前角度单位解释数值 x，返回其正弦。结果在 -1 与 1 之间。

```basic
Deg:sin 30◢
```

## cos

`cos x`　函数或运算符　fx-9860GII / fx-9860GIII

按当前角度单位解释数值 x，返回其余弦。结果在 -1 与 1 之间。

```basic
Deg:cos 60◢
```

## tan

`tan x`　函数或运算符　fx-9860GII / fx-9860GIII

按当前角度单位解释数值 x，返回其正切。在直角的奇数倍处无定义。

```basic
Deg:tan 45◢
```
