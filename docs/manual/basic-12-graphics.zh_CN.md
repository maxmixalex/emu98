# 12. 绘图与坐标系

## 数学坐标

`ViewWindow xmin,xmax,xscale,ymin,ymax,yscale` 按横轴、纵轴顺序给出两个坐标轴的下界、上界和刻度间隔。ClrGraph 清除图形。

```basic
ViewWindow -6,6,1,-3,3,1
ClrGraph
F-Line -4,-2,4,2
PlotOn 0,2
```

线段从 (−4, −2) 延伸到 (4, 2)。最后在纵轴上标出点 (0, 2)。

| 形式 | 参数和效果 |
| --- | --- |
| `PlotOn x,y`　`PlotOff x,y`　`PlotChg x,y` | 标记、擦除、反转点 |
| `F-Line x1,y1,x2,y2` | 给出两端点 |
| `Circle x,y,r` | 指定圆心和半径 |
| `Vertical x`　`Horizontal y` | 指定竖线的横坐标或横线的纵坐标 |
| `DrawGraph`　`DrawStat` | 使用现有函数或统计数据作图 |

## 屏幕坐标

`PxlOn row,col`、`PxlOff row,col` 和 `PxlChg row,col` 直接操作像素，先行后列。`PxlTest(row,col)` 检查像素是否点亮。`Text row,col,item` 在图形屏输出文字或数值。使用文本屏的 [Locate](basic-09-console.zh_CN.md) 时要交换行列。

[目录](basic.zh_CN.md)　[‹ 字符串操作](basic-11-strings.zh_CN.md)　[数值函数 ›](basic-13-numbers.zh_CN.md)
