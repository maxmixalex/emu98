# Coordinate ranges and zoom factors

The VARS menu on the fx-9860GII 2.11 and fx-9860GIII 3.50 reads window and zoom settings. Each expression below yields a real number without redrawing. Start with `ViewWindow -6.3,6.3,1,-3.1,3.1,1,0,6,0.1`. Keep endpoints distinct and choose a pitch that moves toward the end.

Dual Graph maintains independent windows. Names starting with Right refer to the sub-screen. Set it up first on a model supporting Dual Graph. The full-screen dot spacing formula does not apply directly to a split screen.

## Xmin

Return the start for the horizontal axis in the active window.

```basic
Xmin◢
```

## Xmax

Return the end for the horizontal axis in the active window.

```basic
Xmax◢
```

## Xscl

Return the tick spacing for the horizontal axis in the active window.

```basic
Xscl◢
```

## Ymin

Return the start for the vertical axis in the active window.

```basic
Ymin◢
```

## Ymax

Return the end for the vertical axis in the active window.

```basic
Ymax◢
```

## Yscl

Return the tick spacing for the vertical axis in the active window.

```basic
Yscl◢
```

## Tθmin

Return the start for the angle or parameter in the active window.

```basic
Tθmin◢
```

## Tθmax

Return the end for the angle or parameter in the active window.

```basic
Tθmax◢
```

## Tθptch

Return the sampling interval for the angle or parameter in the active window.

```basic
Tθptch◢
```

## RightXmin

Return the start for the horizontal axis in the right window.

```basic
RightXmin◢
```

## RightXmax

Return the end for the horizontal axis in the right window.

```basic
RightXmax◢
```

## RightXscl

Return the tick spacing for the horizontal axis in the right window.

```basic
RightXscl◢
```

## RightYmin

Return the start for the vertical axis in the right window.

```basic
RightYmin◢
```

## RightYmax

Return the end for the vertical axis in the right window.

```basic
RightYmax◢
```

## RightYscl

Return the tick spacing for the vertical axis in the right window.

```basic
RightYscl◢
```

## RightTθmin

Return the start for the angle or parameter in the right window.

```basic
RightTθmin◢
```

## RightTθmax

Return the end for the angle or parameter in the right window.

```basic
RightTθmax◢
```

## RightTθptch

Return the sampling interval for the angle or parameter in the right window.

```basic
RightTθptch◢
```

## Xdot

In full screen the interval between adjacent columns is (Xmax-Xmin)÷126. This gives 0.1 here. Assigning Xdot recalculates Xmax.

```basic
Xdot◢
```

## RightXdot

Return the horizontal coordinate interval between adjacent columns on the right. Read again after changing that window.

```basic
RightXdot◢
```

## Xfct

Read the horizontal zoom factor, here 2. Factor changes both settings.

```basic
Factor 2,3:Xfct◢
```

## Yfct

Read the vertical zoom factor, here 3. It is independent of vertical tick spacing.

```basic
Factor 2,3:Yfct◢
```
