# 使用交互式 SHELL

[CASIO Python](python.zh_CN.md) » [计算器与 Emu98 的使用](python-using.zh_CN.md) » 使用交互式 SHELL  |  [上一页](python-files.zh_CN.md)  |  [下一页](python-transfer.zh_CN.md)

## 启动和退出

在文件列表按 F4 (SHELL) 进入交互提示符。运行脚本也会显示 SHELL。此时可以接着输入一行表达式或命令并按 EXE。`>>>` 是提示符，输入或粘贴源码时应省略。

```text
>>> import math
>>> math.sqrt(81)
9.0
>>> n = 6
>>> n * (n + 1) // 2
21
```

赋值行不显示结果。`import math` 创建名称 `math`。退出 SHELL 后重新打开，只输入 `math.sqrt(81)` 会因名称已清除而失败。

## 历史记录和堆

上下键选择历史行，左右键查看一行中屏幕以外的部分。选中历史行后按 EXE，将它复制到提示符，编辑后再按 EXE 执行。历史行可以包含以前输入的命令，也可以包含当时的输出。

在 PYTHON 内切换画面后仍能看到历史文字，但离开 SHELL 时会清除堆中的对象与绑定。再次启动时显示 `SHELL Initialized`。退出 PYTHON 进入其他模式还会清除历史文字。

| 项目 | fx-9750GIII 和 fx-9860GIII 3.50 |
| --- | --- |
| 命令行 | 最多 127 个字符，不计提示符 |
| 结果行 | 最多 255 个字符 |
| 历史 | 最多 100 行，另有当前提示行 |

## 中断运行

运行脚本时按 AC/ON 请求中断。未捕获的 `KeyboardInterrupt` 会结束当前运算，返回提示符。处理输入错误时宜限定异常类型，例如 `except ValueError:`。裸 `except:` 也可能捕获中断。
