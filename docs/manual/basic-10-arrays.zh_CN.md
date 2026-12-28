# 10. 列表与矩阵

```text
list_item   ::= "List" number "[" index "]"
matrix_item ::= "Mat" name "[" row "," column "]"
```

## List

当前列表文件中的列表编号为 1 至 26，元素下标从 **1** 开始。

| 表达式 | 作用 |
| --- | --- |
| `{4,8,12}→List 1` | 替换整个列表 |
| `7→List 1[2]` | 将第二项从 8 改成 7 |
| `Dim List 1` | 读取长度 |
| `10→Dim List 1` | 设定长度为 10 |
| `SortA(List 1)`　`SortD(List 1)` | 原地升序、降序排列 |

## Seq、Sum 和 Prod

`Seq(expr,var,start,end,step)` 依次给变量取值，返回表达式的值组成的列表。Sum 求和，Prod 求积。下例生成 1、4、9、16、25，结果为 55。

```basic
Seq(I²,I,1,5,1)→List 1
Sum List 1→S
S◢
```

## Mat

| 写法 | 作用 |
| --- | --- |
| `[[1,2][3,4]]→Mat A` | 每对内层方括号表示一行 |
| `Mat A[2,1]` | 读取第 2 行、第 1 列的 3 |
| `{2,3}→Dim Mat B` | 建立二行三列的矩阵 |
| `Fill(0,Mat B)` | 将所有元素置零 |

**数据删除**　`ClrList 1` 清除第一个列表，`ClrMat A` 清除矩阵 A。省略目标可能清空整组数据。部分机型没有矩阵命令。

[目录](basic.zh_CN.md)　[‹ 文本输入与输出](basic-09-console.zh_CN.md)　[字符串操作 ›](basic-11-strings.zh_CN.md)
