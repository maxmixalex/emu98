# 文法与限制

小写名称代表语法成分。方括号表示可选，花括号表示重复零次或多次，竖线分隔备选项。这些记号不写入脚本。nl 表示换行，末行可直接以文件结束。

```text
file      = { statement | sub }
sub       = SUB name nl block END SUB nl
block     = { statement }
statement = TAP key nl
          | HOLD key { , key } FOR duration nl
          | WAIT duration nl
          | STOP nl
          | CALL name nl
          | IF condition THEN nl block END IF nl
          | SELECT CASE Calc.Rom.Series nl
            branch { branch } END SELECT nl
branch    = CASE series nl block
condition = test { AND test }
test      = Calc.IsOn | Calc.Rom.Series <> series
series    = "G" | "GII" | "GIII"
duration  = digits ms | digits [ . fraction ] s
```

`digits` 为一串十进制数字，`fraction` 为一至三位数字。单位紧接数字。参见[标识符](macro-01-source.zh_CN.md)与[按键](macro-02-keys.zh_CN.md)。

## 上限

| 项目 | 上限 |
| --- | --- |
| 文件 | 1 MiB，65 536 行 |
| 每行 | 2 048 个 UTF-16 代码单元 |
| 块嵌套 | 8 层，CASE 占一层 |
| 子过程调用 | 16 层 |
| 单次等待或按住 | 600 秒 |
| 录制或预览 | 4 096 个按键事件或预览操作 |
| 两次操作间 | 执行到第 131 072 行时终止 |

[目录](macro.zh_CN.md)　[‹ 录制、预览与排错](macro-06-playback.zh_CN.md)
