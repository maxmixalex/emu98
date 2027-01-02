# 10. 按需查看测量结果

现在有两种查看读数的办法，报表适合查精确数值，折线图适合看先后变化。下面用菜单让同一个程序提供两种视图。每次选完一项，程序都回到原来的菜单，只有选择退出时才结束。

## 安排菜单的去向

保留上一章的 `SUMMARY`。先把下面的程序保存为 `MEASURE`。它会改写当前文件的 `List 1` 和绘图视窗。

```basic
{18,23,21,17,21}->List 1
Prog "SUMMARY"
N=0=>Stop
Lbl 0
Menu "READINGS","MEAN",1,"RANGE",2,"QUIT",3
Lbl 1
M◢
Goto 0
Lbl 2
R◢
Goto 0
Lbl 3
Stop
```

菜单中的每个选项后面跟着一个标签。选择 RANGE 时从 `Lbl 2` 继续，先显示极差。按 [[key:EXE]] 会执行 `Goto 0`，重新显示菜单。若漏写第一处 `Goto 0`，看完平均数后还会接着显示极差。

## 加入折线图

以下是完整的 `MEASURE`。把菜单的第三个选项改成 GRAPH，原来的退出标签移到 4。图的左右各空出一个单位，上下界也各留一个单位。即使读数完全相同，纵轴仍有足够的范围。

```basic
{18,23,21,17,21}->List 1
Prog "SUMMARY"
N=0=>Stop
Lbl 0
Menu "READINGS","MEAN",1,"RANGE",2,"GRAPH",3,"QUIT",4
Lbl 1
M◢
Goto 0
Lbl 2
R◢
Goto 0
Lbl 3
Min(List 1)-1->A
Max(List 1)+1->B
ClrGraph
ViewWindow 0,N+1,1,A,B,1
If N>1
Then For 2->I To N
F-Line I-1,List 1[I-1],I,List 1[I]
Next
IfEnd
Horizontal M◢
Goto 0
Lbl 4
Stop
```

运行时先选 MEAN，记下 20，再选 GRAPH。折线应在第二个点达到最高，在第四个点达到最低，水平线穿过纵坐标 20。把首行改为 `{14,15,16}->List 1`，这次三个点排成一条上升的直线，参考线通过第二个点。

菜单循环回到 `Lbl 0`，所以不会重新初始化数据。若要改用 STAT 中的读数，先在当前文件的第一列录入数据，再去掉程序的第一行。
