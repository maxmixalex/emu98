# 9. 文本输入与输出

```text
prompt ::= [string] "?" "→" target
write  ::= "Locate" column "," row "," expression
key    ::= "Getkey"
```

## 输入与显示

| 写法 | 行为 |
| --- | --- |
| `"N"?→A` | 显示提示，等待输入数值或表达式，存入 A。 |
| `"READY"` | 在文本屏上输出一行。 |
| `A◢` | 显示 A，按 EXE 继续。 |
| `ClrText` | 清空文本屏。 |
| `Locate 3,2,A` | 在第 3 列第 2 行输出 A。 |

`Locate column,row,item` 的列范围为 **1 至 21**，行为 **1 至 7**，从左上角起算。第三项可以是文字或数值表达式。用短文本覆盖长文本时，先擦除多出的字符。图形屏的 [Text](basic-12-graphics.zh_CN.md) 参数顺序相反。

## Getkey

无按键时返回 0。长按会反复读到相同键码。下面先等待所有键释放，再轮询，直至读取到非零值。

```basic
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
ClrText
Locate 1,1,"KEY"
Locate 5,1,K
K◢
```

[目录](basic.zh_CN.md)　[‹ 子程序与终止](basic-08-calls.zh_CN.md)　[列表与矩阵 ›](basic-10-arrays.zh_CN.md)
