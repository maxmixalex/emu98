# 创建和执行文件

下文的功能键以 fx-9750GIII 和 fx-9860GIII 的英文界面为准。同一按键在不同画面的作用由下方标签决定。

<a id="section-1"></a>

## 创建文件

在主菜单中选择 PYTHON。从文件列表按 [[key:F3]] (NEW)，输入 `AREA` 并按 [[key:EXE]]。计算器补上 `.py`。空目录只显示 NEW 和 SHELL，其他功能会在有文件后出现。

名称使用一至八个英文字母或数字，以字母开头。避开 Python 关键字和内置模块名。文件名不区分大小写，源码中的变量则区分大小写。`Length` 与 `length` 可以同时存在。

<a id="section-2"></a>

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

两个分支的语句体都比 `if` 向右缩进一级，`else` 与 `if` 在同一列。若要在任一分支结束后执行同一条语句，把光标移回首列。例如，在文件末尾加上 `print("Done")`，分别用正负半径运行。如果只有半径大于或等于零时才显示消息，该行仍在 `else` 内。

<a id="section-3"></a>

## 运行和定位错误

在脚本编辑器中按 [[key:F2]] (RUN)，输入 `2`，应得到接近 12.566 的数。按 [[key:EXIT]] 回到编辑器。也可以在文件列表中选择文件并按 [[key:F1]] (RUN)。这时退出 SHELL 返回文件列表。

出错时记下文件名、行号和最后一行的异常类型。用 OPEN 进入该文件，在 JUMP 中选 LINE 并输入行号。若提示语法错误，还需检查上一行有无未闭合的括号或字符串。

| 输入 | 最后成功执行的操作 | 结果 |
| --- | --- | --- |
| `2` | 用圆周率乘半径的平方 | 约 `12.566` |
| `0` | 按相同公式计算 | 零 |
| `-1` | 判断 `r < 0` | `Negative` |
| `2 cm` | 读入一行文本 | 转换时引发 `ValueError` |

输入 `2 cm` 时，程序还没执行到比较就已停止。要让用户原地重试，把转换放在循环内。单位写在提示符中，输入时只需给出数值。

```python
from math import pi

while True:
    text = input("Radius (cm)? ")
    if text == "":
        break
    try:
        r = float(text)
    except ValueError:
        print("Number?")
        continue
    if r < 0:
        print("Negative")
        continue
    print(pi * r * r, "cm^2")
```

把这一版另存为 `AREA2.py`。在文件列表运行，依次输入表中的四项，再输入空行。空行在转换前就使循环结束。随后按 [[key:EXIT]] 返回列表，原来的 `AREA.py` 仍保留在其中。
