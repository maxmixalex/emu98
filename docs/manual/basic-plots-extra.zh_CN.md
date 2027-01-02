# 直接绘图与图形函数

fx-9860GII 2.11 和 fx-9860GIII 3.50 的 PRGM 提供两种绘图方式。`Graph` 语句立即在当前窗口作图。要反复使用一个公式，先选择类型，把公式保存在相应的函数区，再用 `DrawGraph` 绘制。前者不要求预先定义 Y1，后者允许选择多个公式。绘图和设置语句均无返回值。

例如，先执行 `ViewWindow -4,4,1,-4,4,1`。下面的单行示例在这个窗口内运行。式子须能在取样点求实数值，图形超出窗口的部分不可见。极坐标和参数曲线还要设置 T、θ 的范围与非零步长。

## Graph Y=

`Graph Y=expr`

以 X 为自变量，画出表达式给出的纵坐标。这里得到经过原点、斜率为 1 的直线。

```basic
Graph Y=X
```

## Graph Y>

`Graph Y>expr`

填充直线 Y=X 上方的区域。边界上的点不满足严格不等式。

```basic
Graph Y>X
```

## Graph Y<

`Graph Y<expr`

填充直线 Y=X 下方的区域，不包含直线本身。

```basic
Graph Y<X
```

## Graph Y≥

`Graph Y≥expr`

填充直线 Y=X 上方的区域，含边界。例如点 (1,1) 满足此式。

```basic
Graph Y≥X
```

## Graph Y≤

`Graph Y≤expr`

填充直线 Y=X 下方的区域，含边界。例如原点属于解集。

```basic
Graph Y≤X
```

## Graph X=

`Graph X=expr`

指定固定的横坐标。这里得到一条经过 (2,0) 的竖直线。

```basic
Graph X=2
```

## Graph X>

`Graph X>expr`

填充竖直线 X=2 右侧的区域，不含边界。

```basic
Graph X>2
```

## Graph X<

`Graph X<expr`

填充竖直线 X=2 左侧的区域。例如原点位于其中，点 (2,0) 除外。

```basic
Graph X<2
```

## Graph X≥

`Graph X≥expr`

填充竖直线 X=2 及其右侧区域。点 (2,0) 在边界上，属于解集。

```basic
Graph X≥2
```

## Graph X≤

`Graph X≤expr`

填充竖直线 X=2 及其左侧区域。

```basic
Graph X≤2
```

## Graph r=

`Graph r=expr`

按极角 θ 取样，表达式给出半径。本例用弧度画半径为 2 的圆，角度单位随之改变。

```basic
Rad:ViewWindow -4,4,1,-4,4,1,0,2π,0.05:Graph r=2
```

## Graph(X,Y)=(

`Graph(X,Y)=(xexpr,yexpr)`

两式使用同一个参数 T，依次给出横纵坐标。本例沿抛物线从左到右取样。

```basic
ViewWindow -4,4,1,-4,4,1,-2,2,0.1:Graph(X,Y)=(T,T²)
```

## Graph ∫

`Graph ∫expr,lower,upper`

绘制被积函数，填充积分区间并显示定积分。本例为 8/3。区间内有奇点时应先分析积分是否存在。

```basic
Graph ∫X²,0,2
```

## Plot

`Plot x,y`

按数学坐标指定点，随后可用 Line 连接最近的两个点。横坐标在前。

```basic
Plot 0,0:Plot 1,2:Line
```

## Y=Type

将随后登记的图形函数类型设为直角坐标函数。这一设置本身不画图。

```basic
Y=Type
```

## r=Type

将随后登记的图形函数类型设为极坐标式。这一设置本身不画图。

```basic
r=Type
```

## ParamType

将随后登记的图形函数类型设为成对的 Xt、Yt 参数式。这一设置本身不画图。

```basic
ParamType
```

## X=Type

将随后登记的图形函数类型设为竖直直线。这一设置本身不画图。

```basic
X=Type
```

## Y>Type

将随后登记的图形函数类型设为Y> 形式的不等式。这一设置本身不画图。

```basic
Y>Type
```

## Y<Type

将随后登记的图形函数类型设为Y< 形式的不等式。这一设置本身不画图。

```basic
Y<Type
```

## Y≥Type

将随后登记的图形函数类型设为Y≥ 形式的不等式。这一设置本身不画图。

```basic
Y≥Type
```

## Y≤Type

将随后登记的图形函数类型设为Y≤ 形式的不等式。这一设置本身不画图。

```basic
Y≤Type
```

## X>Type

将随后登记的图形函数类型设为X> 形式的不等式。这一设置本身不画图。

```basic
X>Type
```

## X<Type

将随后登记的图形函数类型设为X< 形式的不等式。这一设置本身不画图。

```basic
X<Type
```

## X≥Type

将随后登记的图形函数类型设为X≥ 形式的不等式。这一设置本身不画图。

```basic
X≥Type
```

## X≤Type

将随后登记的图形函数类型设为X≤ 形式的不等式。这一设置本身不画图。

```basic
X≤Type
```

## G SelOn

`G SelOn number`

选中 GRAPH 的指定函数区。编号从 1 开始，例中使用已经登记的第一个公式。选择状态与公式内容分开保存。

```basic
G SelOn 1
```

## G SelOff

`G SelOff number`

取消选择 GRAPH 的指定函数区。编号从 1 开始，例中使用已经登记的第一个公式。选择状态与公式内容分开保存。

```basic
G SelOff 1
```

## T SelOn

`T SelOn number`

选中 TABLE 的指定函数区。编号从 1 开始，例中使用已经登记的第一个公式。选择状态与公式内容分开保存。

```basic
T SelOn 1
```

## T SelOff

`T SelOff number`

取消选择 TABLE 的指定函数区。编号从 1 开始，例中使用已经登记的第一个公式。选择状态与公式内容分开保存。

```basic
T SelOff 1
```

## D SelOn

`D SelOn number`

选中 DYNA 的指定函数区。编号从 1 开始，例中使用已经登记的第一个公式。选择状态与公式内容分开保存。

```basic
D SelOn 1
```

## D SelOff

`D SelOff number`

取消选择 DYNA 的指定函数区。编号从 1 开始，例中使用已经登记的第一个公式。选择状态与公式内容分开保存。

```basic
D SelOff 1
```

## G-Connect

连接相邻采样点。取样过疏时线段可能跨过间断点。

```basic
G-Connect:Graph Y=X²
```

## G-Plot

只画采样点，便于检查曲线的采样密度。

```basic
G-Plot:Graph Y=X²
```

## IneqTypeAnd

多条不等式取交集。先在 GRAPH 选择 Y>X 和 Y<2，着色部分同时满足两式。

```basic
IneqTypeAnd:DrawGraph
```

## IneqTypeOr

多条不等式取并集。选择 Y>X 和 Y<2 后，满足任意一式即可着色。

```basic
IneqTypeOr:DrawGraph
```

## FuncOn

绘图与跟踪时显示公式。

```basic
FuncOn
```

## FuncOff

隐藏公式，图形仍可见。

```basic
FuncOff
```

## SimulOn

同时绘出所选曲线。

```basic
SimulOn
```

## SimulOff

按函数区编号依次绘制。

```basic
SimulOff
```

## DerivOn

跟踪和生成函数表时显示导数。

```basic
DerivOn
```

## DerivOff

省去导数的显示。

```basic
DerivOff
```

## S-L-Normal

将草图的默认线型设为普通实线。这里的设置还影响后续线段。

```basic
S-L-Normal:F-Line 0,0,3,2
```

## S-L-Thick

将草图的默认线型设为粗实线。这里的设置还影响后续线段。

```basic
S-L-Thick:F-Line 0,0,3,2
```

## S-L-Broken

将草图的默认线型设为粗虚线。这里的设置还影响后续线段。

```basic
S-L-Broken:F-Line 0,0,3,2
```

## S-L-Dot

将草图的默认线型设为点线。这里的设置还影响后续线段。

```basic
S-L-Dot:F-Line 0,0,3,2
```

## Y1

`Yk`

VARS 的 GRPH 菜单提供直角坐标或不等式函数引用。函数区编号 1 至 20，例中覆盖第一个区。引用前须有定义。普通字母后接数字不能代替图形记号。

```basic
Y=Type:"X²"->\Y 1
```

## r1

`rk`

VARS 的 GRPH 菜单提供极坐标函数引用。函数区编号 1 至 20，例中覆盖第一个区。引用前须有定义。普通字母后接数字不能代替图形记号。

```basic
r=Type:"2"->𝐫1
```

## X1

`Xk`

VARS 的 GRPH 菜单提供竖直线引用。函数区编号 1 至 20，例中覆盖第一个区。引用前须有定义。普通字母后接数字不能代替图形记号。

```basic
X=Type:"2"->\X 1
```

## Xt1

`Xtk`

VARS 的 GRPH 菜单提供参数曲线的横坐标引用。函数区编号 1 至 20，例中覆盖第一个区。引用前须有定义。普通字母后接数字不能代替图形记号。

```basic
ParamType:"T"->\Xt 1:"T²"->\Yt 1
```

## Yt1

`Ytk`

VARS 的 GRPH 菜单提供参数曲线的纵坐标引用。函数区编号 1 至 20，例中覆盖第一个区。引用前须有定义。普通字母后接数字不能代替图形记号。

```basic
ParamType:"T"->\Xt 1:"T²"->\Yt 1
```
