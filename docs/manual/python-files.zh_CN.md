# 创建和执行文件

[CASIO Python](python.zh_CN.md) » [计算器与 Emu98 的使用](python-using.zh_CN.md) » 创建和执行文件  |  [上一页](python-using.zh_CN.md)  |  [下一页](python-shell.zh_CN.md)

下文的功能键以 fx-9750GIII 和 fx-9860GIII 的英文界面为准。同一按键在不同画面的作用由下方标签决定。

## 创建文件

在主菜单中选择 PYTHON。从文件列表按 F3 (NEW)，输入 `AREA` 并按 EXE。计算器补上 `.py`。空目录只显示 NEW 和 SHELL，其他功能会在有文件后出现。

名称使用一至八个英文字母或数字，以字母开头。避开 Python 关键字和内置模块名。文件名不区分大小写，源码中的变量则区分大小写。`Length` 与 `length` 可以同时存在。

## 编辑与保存

```python
from math import pi

r = float(input("Radius? "))
if r < 0:
    print("Negative")
else:
    print(pi * r * r)
```

在 CHAR 中选择字符，在 CATALOG 中查询函数或导入语句。COM 菜单可插入条件或循环的语句框架。将光标移动到相应位置后，填入条件和语句体。输入冒号后，检查下一行是否已自动缩进。

FILE 菜单中的 SAVE 覆盖当前文件。另存为 用另一个名称保存。要保留原始输入，在修改之前先另存一份。

## 运行和定位错误

在脚本编辑器中按 F2 (RUN)，输入 `2`，应得到接近 12.566 的数。按 EXIT 回到编辑器。也可以在文件列表中选择文件并按 F1 (RUN)。这时退出 SHELL 返回文件列表。

出错时记下文件名、行号和最后一行的异常类型。用 OPEN 进入该文件，在 JUMP 中选 LINE 并输入行号。若提示语法错误，还需检查上一行有无未闭合的括号或字符串。
