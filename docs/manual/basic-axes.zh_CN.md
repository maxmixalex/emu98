# 坐标范围和缩放系数

fx-9860GII 2.11 和 fx-9860GIII 3.50 的 VARS 菜单可以读取窗口和缩放设置。下面的表达式取回一个实数，不会重画屏幕。先执行 `ViewWindow -6.3,6.3,1,-3.1,3.1,1,0,6,0.1`。改变区间时应使两端不同，步长应使参数向终值推进。

双图模式有独立的左右窗口。以 Right 开头的量对应右侧副屏，须在支持 Dual Graph 的机型上先设置副屏。全屏的像素间距公式不能直接套用于半屏。

## Xmin

返回当前窗口横轴的起点。

```basic
Xmin◢
```

## Xmax

返回当前窗口横轴的终点。

```basic
Xmax◢
```

## Xscl

返回当前窗口横轴的刻度间隔。

```basic
Xscl◢
```

## Ymin

返回当前窗口纵轴的起点。

```basic
Ymin◢
```

## Ymax

返回当前窗口纵轴的终点。

```basic
Ymax◢
```

## Yscl

返回当前窗口纵轴的刻度间隔。

```basic
Yscl◢
```

## Tθmin

返回当前窗口极角或参数的起点。

```basic
Tθmin◢
```

## Tθmax

返回当前窗口极角或参数的终点。

```basic
Tθmax◢
```

## Tθptch

返回当前窗口极角或参数的取样间隔。

```basic
Tθptch◢
```

## RightXmin

返回右窗横轴的起点。

```basic
RightXmin◢
```

## RightXmax

返回右窗横轴的终点。

```basic
RightXmax◢
```

## RightXscl

返回右窗横轴的刻度间隔。

```basic
RightXscl◢
```

## RightYmin

返回右窗纵轴的起点。

```basic
RightYmin◢
```

## RightYmax

返回右窗纵轴的终点。

```basic
RightYmax◢
```

## RightYscl

返回右窗纵轴的刻度间隔。

```basic
RightYscl◢
```

## RightTθmin

返回右窗极角或参数的起点。

```basic
RightTθmin◢
```

## RightTθmax

返回右窗极角或参数的终点。

```basic
RightTθmax◢
```

## RightTθptch

返回右窗极角或参数的取样间隔。

```basic
RightTθptch◢
```

## Xdot

全屏相邻两列间的横坐标差是 (Xmax-Xmin)÷126。上述窗口返回 0.1。写入 Xdot 会重新计算 Xmax。

```basic
Xdot◢
```

## RightXdot

返回右窗相邻两列对应的横坐标差。修改右窗范围后应重新读取。

```basic
RightXdot◢
```

## Xfct

返回横向缩放系数，此处为 2。Factor 同时改写两个系数。

```basic
Factor 2,3:Xfct◢
```

## Yfct

返回纵向缩放系数，此处为 3。它与纵轴刻度间隔互相独立。

```basic
Factor 2,3:Yfct◢
```
