# 14. 统计与矩阵运算

## 列表结果

设 `{2,5,9}→List 1`。下列函数返回新结果。要保留结果，请显式赋值。

| 表达式 | 结果 | 含义 |
| --- | --- | --- |
| `Sum List 1`　`Prod List 1` | 16，90 | 和与积 |
| `Cuml List 1` | `{2,7,16}` | 前缀和，长度不变 |
| `ΔList 1` | `{3,4}` | 后项减前项，长度减一 |
| `Mean(List 1)`　`Median(List 1)` | 16÷3，5 | 算术平均数与中位数 |

## 改写与返回

| 形式 | 目标和约束 |
| --- | --- |
| `Fill(0,List 1)` | 原地写零，保留长度。`ClrList 1` 则清除列表。 |
| `SortA(List 1,List 2)` | 按 List 1 升序重排两个等长列表，保留数据配对。 |
| `Trn Mat A` | 返回转置。m 行 n 列变为 n 行 m 列。 |
| `Identity 3` | 返回三阶单位矩阵。 |
| `Augment(Mat A,Mat B)` | 水平拼接，行数必须相同。 |
| `Mat A×Mat B` | 左侧列数必须等于右侧行数。 |

## 维数检查

```basic
[[1,2,3][4,5,6]]→Mat A
Trn Mat A→Mat B
Mat A×Mat B→Mat C
Mat C[1,2]◢
```

A 的形状为 2×3，B 为 3×2，C 为 2×2。第 1 行与第 2 列的点积为 32。若出现维数错误，用 `Dim Mat A` 和 `Dim Mat B` 检查两个操作数。

[目录](basic.zh_CN.md)　[‹ 数值函数](basic-13-numbers.zh_CN.md)　[源码位置与断点 ›](basic-15-debug.zh_CN.md)
