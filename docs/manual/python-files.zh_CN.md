# 创建和执行文件

下文的功能键以 fx-9750GIII 和 fx-9860GIII 的英文界面为准。同一按键在不同画面的作用由下方标签决定。

<a id="section-1"></a>

## 创建文件

在主菜单中选择 PYTHON。从文件列表按 [[key:F3]] (NEW)，输入 `AREA` 并按 [[key:EXE]]。计算器补上 `.py`。空目录只显示 NEW 和 SHELL，其他功能会在有文件后出现。

名称使用一至八个英文字母或数字，以字母开头。避开 Python 关键字和内置模块名。文件名不区分大小写，源码中的变量则区分大小写。`Length` 与 `length` 可以同时存在。

在命名画面中，[[key:F5]] (A↔a) 切换字母大小写。文件名和目录名由存储管理器处理，导入时还要遵守 Python 的名称规则。以数字开头的名称和保留字会使脚本无法正常运行。若文件名与内置模块相同，另取一个能表明用途的名称，例如 `angles.py`。

在文件列表中，按 [[key:F6]] (SRC)，输入文件名的一部分，再按 [[key:EXE]]。文件搜索不区分大小写。要查某条语句，须先打开文件，再使用脚本编辑器中的字符搜索。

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

在脚本编辑器中，[[key:F4]] (CHAR) 打开字母、符号和运算符菜单。也可用 CATALOG 选取函数或导入语句。输入这里的条件分支时，依次按 [[key:F6]]、[[key:F1]] (COM)、[[key:F2]] (ifelse)。光标停在 `if` 的条件处，两个分支的语句行各自动缩进两个空格。

FILE 菜单的 SAVE 覆盖当前文件，SV·AS 用另一个名称保存。若要保留原来的面积公式，可以先用 SV·AS 保存一份新文件，再在其中修改换算方法。

两个分支的语句体都比 `if` 向右缩进一级，`else` 与 `if` 在同一列。若要在任一分支结束后都执行 `print("Done")`，把这一行写在首列。若与 `print(pi * r * r)` 对齐，它就属于 `else`，只在输入的半径非负时显示消息。

<a id="section-3"></a>

## 运行和定位错误

在脚本编辑器中按 [[key:F2]] (RUN)。若出现保存提示，按 [[key:F1]] (Yes) 保存后运行。在 `Radius?` 后输入 `2`，按 [[key:EXE]]，屏幕上显示约 12.566，即半径为 2 的圆的面积。按 [[key:EXIT]] 回到编辑器。也可以在文件列表选定文件后按 [[key:F1]] (RUN) 或 [[key:EXE]]，这时退出 SHELL 返回文件列表。

异常报告给出文件名和行号。若要转到这一行，在文件列表选中该文件并按 [[key:F2]] (OPEN)。从编辑器依次按 [[key:F6]]、[[key:F3]] (JUMP)、[[key:F3]] (LINE)，输入行号后按 [[key:EXE]]。遇到语法错误时，未闭合的括号或引号还可能在所指位置之前。

知道要找的名称时，按 [[key:F6]]、[[key:F4]] (SRC)，输入文字并按 [[key:EXE]]。编辑器从文件开头开始查找，把光标移到首个匹配处。若底部仍显示 SRC，按 [[key:F1]] (SRC) 继续查找。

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

把这一版另存为 `AREA2.py`。输入 `2 cm` 时，转换失败，程序显示 `Number?` 并重新等待一个半径。输入 `0` 得到零面积。直接按 [[key:EXE]] 输入空行，`break` 在转换前就结束了循环。此时按 [[key:EXIT]] 返回启动脚本的画面。
