# 函数表、动态图和递推设置

以下用 fx-9860GII 2.11 和 fx-9860GIII 3.50 的 PRGM 记号。TABLE 可以使用等距数据或列表。DYNA 和 RECUR 还需要相应的模式，fx-7400GII 和 fx-7400GIII 没有这两项。设置语句改变后续运算条件，不返回结果。范围变量可以读取，也可以用赋值改变。

在 TABLE 的第一区选择 Y1=X²。执行下例可得到五个平方数。用 `VarList` 指定一列不等距数据后，F Start、F End 和 F pitch 仍然保存着原值，直至再用 `VarRange` 才重新参与制表。

```basic
VarRange
1->F Start:5->F End:1->F pitch
DispF-Tbl
```

与函数表不同，递推的下一行可能取决于上一行。以余额每期翻倍后再存入 1 为例，初值为 1，前三项依次是 1、3、7。下面的记法用于计算器上的 PRGM。从 RECUR 菜单输入带下标的公式和初值记号，不能把它们拆成普通字母和数字。先取消其他递推式的选择。此例覆盖序列 a 和范围设置。

```text
aₙ₊₁Type
"2aₙ+1"->aₙ₊₁
Sel a1
1->a1
1->R Start:6->R End
R SelOn aₙ₊₁
DispR-Tbl
```

第六项应为 63。把 `ΣdispOn` 插到最后一行之前，可以比较每期余额和逐项累加的结果。

## F Start

设置第一行自变量的值。可以是负数或小数。

```basic
1->F Start
```

## F End

设置自变量界限。序列从起点按步长推进，未必恰好落在终点。

```basic
5->F End
```

## F pitch

设置相邻两行自变量之差。不能为零。步长过小可能使行数超过表容量。

```basic
0.5->F pitch
```

## F Result

取回函数表的矩阵并覆盖 Mat A。须先生成表，并在支持矩阵的机型上使用。

```basic
F Result->Mat A
```

## D Var

`D Var variable`

指定动态图中变化的系数。先在 DYNA 选择含 A 的式子，例如 AX²。公式中其他系数保留原值。

```basic
D Var A
```

## D Start

设置动态图第一帧使用的系数值。

```basic
1->D Start
```

## D End

指定变化范围的另一端。D Start 为 1、步长为 1 时，系数依次经过 1 到 5。

```basic
5->D End
```

## D pitch

指定系数增量。取非零值。要改变相邻图形之间的差别，调整这个值而非绘图速度。

```basic
1->D pitch
```

## LocusOn

保留历次曲线的轨迹。先在 DYNA 中设定公式、系数与范围。

```basic
LocusOn:DrawDyna
```

## LocusOff

关闭轨迹叠加，便于跟踪单条曲线的移动。须先设置动态图。

```basic
LocusOff:DrawDyna
```

## Y=DrawSpeedNorm

Y= 型动态图逐列采样，适合检查狭窄的峰。

```basic
Y=DrawSpeedNorm
```

## Y=DrawSpeedHigh

Y= 型动态图隔一列取样以加快绘图。可能漏掉较窄的峰。

```basic
Y=DrawSpeedHigh
```

## R Start

递推表的起始下标。用整数。设置表格的显示范围不会代替初值。

```basic
1->R Start
```

## R End

递推表的末下标。起点 1、终点 6 包含六个项。终点应容纳所需的初值。

```basic
6->R End
```

## R Result

以矩阵形式取回已生成的递推表。结果进入 MatAns，例中同时覆盖 Mat B。无表时出错。

```basic
R Result->Mat B
```

## ΣdispOn

在已设定的递推表中加上从首项累加到当前项的和。

```basic
ΣdispOn:DispR-Tbl
```

## ΣdispOff

隐藏累加和列，保留原递推公式。

```basic
ΣdispOff:DispR-Tbl
```

## R SelOn

`R SelOn formula`

选中已登记的一阶递推式，使之参加制表。参数是对应的递推记号。

```basic
R SelOn an+1
```

## R SelOff

`R SelOff formula`

从制表选择中移除指定的递推式，保留公式。

```basic
R SelOff an+1
```

## aₙType

指定 RECUR 公式类型，直接由下标计算通项。从 RECUR 的 TYPE 菜单输入。

```text
aₙType
```

## aₙ₊₁Type

指定 RECUR 公式类型，用前一项计算下一项，须给一个初值。从 RECUR 的 TYPE 菜单输入。

```text
aₙ₊₁Type
```

## aₙ₊₂Type

指定 RECUR 公式类型，用前两项计算下一项，须给两个相邻初值。从 RECUR 的 TYPE 菜单输入。

```text
aₙ₊₂Type
```

## aₙ

在 RECUR 中登记序列 a 的公式，覆盖同一位置。此处须用公式记号，类型须与 aₙ 匹配。

```text
aₙType
"n²"->aₙ
```

## a0

下标 0 处的初值。下标从 0 起时使用。

```text
1->a0
```

## aₙ₊₁

在 RECUR 中登记序列 a 的公式，覆盖同一位置。此处须用公式记号，类型须与 aₙ₊₁ 匹配。

```text
aₙ₊₁Type
"2aₙ+1"->aₙ₊₁
```

## a1

下标 1 处的初值。从 1 起时为首项，从 0 起的二阶式用它作为第二项。

```text
1->a1
```

## aₙ₊₂

在 RECUR 中登记序列 a 的公式，覆盖同一位置。此处须用公式记号，类型须与 aₙ₊₂ 匹配。

```text
aₙ₊₂Type
"aₙ₊₁+aₙ"->aₙ₊₂
```

## a2

下标 2 处的初值。二阶式从 1 起时的第二项。

```text
1->a2
```

## aₙStart

WEB 图上序列 a 的起始位置。要改变递推表本身的首项，请修改初值。

```basic
0.5->aₙStart
```

## Σaₙ

选择序列 a 的累加和。先在 RECUR 定义并选中通项，其他类型要用与其下标一致的求和记号。

```text
Σaₙ
```

## bₙ

在 RECUR 中登记序列 b 的公式，覆盖同一位置。此处须用公式记号，类型须与 bₙ 匹配。

```text
aₙType
"n²"->bₙ
```

## b0

下标 0 处的初值。下标从 0 起时使用。

```text
1->b0
```

## bₙ₊₁

在 RECUR 中登记序列 b 的公式，覆盖同一位置。此处须用公式记号，类型须与 bₙ₊₁ 匹配。

```text
aₙ₊₁Type
"2bₙ+1"->bₙ₊₁
```

## b1

下标 1 处的初值。从 1 起时为首项，从 0 起的二阶式用它作为第二项。

```text
1->b1
```

## bₙ₊₂

在 RECUR 中登记序列 b 的公式，覆盖同一位置。此处须用公式记号，类型须与 bₙ₊₂ 匹配。

```text
aₙ₊₂Type
"bₙ₊₁+bₙ"->bₙ₊₂
```

## b2

下标 2 处的初值。二阶式从 1 起时的第二项。

```text
1->b2
```

## bₙStart

WEB 图上序列 b 的起始位置。要改变递推表本身的首项，请修改初值。

```basic
0.5->bₙStart
```

## Σbₙ

选择序列 b 的累加和。先在 RECUR 定义并选中通项，其他类型要用与其下标一致的求和记号。

```text
Σbₙ
```

## cₙ

在 RECUR 中登记序列 c 的公式，覆盖同一位置。此处须用公式记号，类型须与 cₙ 匹配。

```text
aₙType
"n²"->cₙ
```

## c0

下标 0 处的初值。下标从 0 起时使用。

```text
1->c0
```

## cₙ₊₁

在 RECUR 中登记序列 c 的公式，覆盖同一位置。此处须用公式记号，类型须与 cₙ₊₁ 匹配。

```text
aₙ₊₁Type
"2cₙ+1"->cₙ₊₁
```

## c1

下标 1 处的初值。从 1 起时为首项，从 0 起的二阶式用它作为第二项。

```text
1->c1
```

## cₙ₊₂

在 RECUR 中登记序列 c 的公式，覆盖同一位置。此处须用公式记号，类型须与 cₙ₊₂ 匹配。

```text
aₙ₊₂Type
"cₙ₊₁+cₙ"->cₙ₊₂
```

## c2

下标 2 处的初值。二阶式从 1 起时的第二项。

```text
1->c2
```

## cₙStart

WEB 图上序列 c 的起始位置。要改变递推表本身的首项，请修改初值。

```basic
0.5->cₙStart
```

## Σcₙ

选择序列 c 的累加和。先在 RECUR 定义并选中通项，其他类型要用与其下标一致的求和记号。

```text
Σcₙ
```

## Sel a0

在 RECUR 范围设置中选择以 0 为初项下标。初值要另行指定。

```text
Sel a0
```

## Sel a1

在 RECUR 范围设置中选择以 1 为初项下标。初值要另行指定。

```text
Sel a1
```
