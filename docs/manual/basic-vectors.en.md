# Vectors and filling arrays

Vector memories are available on the fx-9860GII 2.11, fx-9860GIII 3.50 and fx-9750GIII 3.50. The fx-9750GII 2.04, fx-7400GII and fx-7400GIII lack these vector commands. The programs overwrite the vector slots they name. Vector results also have a VctAns memory. The list and matrix forms of `Fill` are independent of vector support.

## Vct

`Vct name`

Reference or replace a vector named A through Z. Use one row for a row vector or one component per row for a column vector. Dimensions are bounded by 999 and available memory.

```basic
[[3,4]]->Vct A:Vct A◢
```

## DotP

`DotP(u,v)`

Sum products of corresponding components to give a scalar. Both vectors must have the same number of components. The result here is three times one plus four times two, or 11.

```basic
[[3,4]]->Vct A:[[1,2]]->Vct B
DotP(Vct A,Vct B)◢
```

## CrossP

`CrossP(u,v)`

Compute a cross product. The two unit vectors in this three-dimensional example span the xy plane and give a result along positive z. Reversing the arguments reverses the direction. Arbitrary lengths do not define spatial vectors.

```basic
[[1,0,0]]->Vct A:[[0,1,0]]->Vct B
CrossP(Vct A,Vct B)◢
```

## Angle

`Angle(u,v)`

Return the angle between nonzero vectors in the selected angle unit. Dimensions must agree. A zero vector has no direction. The example gives 90 degrees.

```basic
Deg:[[1,0]]->Vct A:[[0,1]]->Vct B
Angle(Vct A,Vct B)◢
```

## UnitV

`UnitV(u)`

Return a unit vector in the same direction without modifying the argument. A zero-length vector cannot be normalized. The example gives components 0.6 and 0.8.

```basic
[[3,4]]->Vct A:UnitV(Vct A)◢
```

## Norm

`Norm(u)`

Return the magnitude, zero for a zero vector. The opening parenthesis distinguishes this function from the Norm display setting.

```basic
[[3,4]]->Vct A:Norm(Vct A)◢
```

## Fill

`Fill(value,target)`

Replace every element of an allocated list or matrix by the same value while retaining its dimensions. Allocate the destination first. The operation overwrites the original data in place.

```basic
3->Dim List 1:Fill(7,List 1):List 1◢
```
