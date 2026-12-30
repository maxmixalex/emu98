# 计算器报告的错误

## Syntax ERROR 与 Go ERROR

遇到 Syntax ERROR 时，从出错语句前一个分隔符开始读，核对括号、引号、参数个数和块末尾的命令。编辑器能将一行保存为[记号](basic-02-tokens.zh_CN.md)，计算器执行时仍要检查这些记号能否组成合法的语句。

遇到 Go ERROR 时，`Goto` 和 `Menu` 的目标应在当前程序中查找，`Prog` 的目标应在主存储器中查找。若只有电脑上有被调程序，先将它发送到同一台计算器。

## Dim ERROR 与 Ma ERROR

Dim ERROR 常见于下标越界或矩阵尺寸不匹配。检查 `Dim List 1`、`Dim Mat A` 和当前下标。Ma ERROR 涉及数值范围或运算定义域。把复杂表达式分成几步，在除法、对数或开方之前停下来，检查实际传入的值。
