# 子程序与返回

| 命令 | 执行位置 |
| --- | --- |
| `Prog "AREA"` | 转到主存储器中 AREA 的首条语句。 |
| `Return` | 返回到调用方 Prog 之后。主程序中执行会结束运行。 |
| `Stop` | 无论调用深度，结束整个程序。 |

## 通过变量传值

Prog 只接受带双引号的程序名。约定 A 保存输入半径，S 保存返回的面积。先将下面的子程序单独保存为 **AREA** 并发送到主存储器。

```basic
π×A²→S
Return
```

另建主程序。输入 2，主程序显示 4π 对应的数值。

```basic
?→A
Prog "AREA"
S◢
```

子程序执行至末尾也会返回。所有调用层共享变量，内层循环复用外层的计数器会改变外层的执行次数。遇到 Go ERROR 时检查[名称编码](basic-02-tokens.zh_CN.md)。

[目录](basic.zh_CN.md)　[‹ 标签、计数与菜单](basic-06-labels.zh_CN.md)　[文本屏与按键 ›](basic-08-console.zh_CN.md)
