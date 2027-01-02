# 向量与填充

fx-9860GII 2.11、fx-9860GIII 3.50 与 fx-9750GIII 3.50 提供向量存储区。fx-9750GII 2.04、fx-7400GII 和 fx-7400GIII 没有这组向量命令。下列程序覆盖用到的向量；向量计算的结果还可以保存在 VctAns 中。`Fill` 对列表或矩阵的用法独立于向量功能。

## Vct

`Vct name`

引用或替换 A 到 Z 的一个向量。将分量放在同一行构成行向量，每行一个分量构成列向量。长度受可用内存限制，单个维数上限为 999。

```basic
[[3,4]]->Vct A:Vct A◢
```

## DotP

`DotP(u,v)`

把对应分量的乘积相加，返回标量。两个向量的分量数须相同。示例为 3×1 加 4×2，结果 11。

```basic
[[3,4]]->Vct A:[[1,2]]->Vct B
DotP(Vct A,Vct B)◢
```

## CrossP

`CrossP(u,v)`

求叉积。三维例中两个单位向量张成 xy 平面，结果沿正 z 轴。交换实参，方向反转。不可把任意长度的向量当作空间向量传入。

```basic
[[1,0,0]]->Vct A:[[0,1,0]]->Vct B
CrossP(Vct A,Vct B)◢
```

## Angle

`Angle(u,v)`

返回两个非零向量的夹角，单位由角度设置决定。分量数必须一致。零向量没有方向。示例为 90 度。

```basic
Deg:[[1,0]]->Vct A:[[0,1]]->Vct B
Angle(Vct A,Vct B)◢
```

## UnitV

`UnitV(u)`

返回与输入同向、长度为 1 的新向量。原向量不变。长度为零时无法归一化。例中两个分量为 0.6、0.8。

```basic
[[3,4]]->Vct A:UnitV(Vct A)◢
```

## Norm

`Norm(u)`

求向量长度，零向量的长度为 0。与改变数值显示格式的 Norm 命令不同，这个函数需要左括号。

```basic
[[3,4]]->Vct A:Norm(Vct A)◢
```

## Fill

`Fill(value,target)`

将已分配列表或矩阵的各元素替换成相同的数，保留维数。先指定目标的大小。此操作会直接覆盖原始数据。

```basic
3->Dim List 1:Fill(7,List 1):List 1◢
```
