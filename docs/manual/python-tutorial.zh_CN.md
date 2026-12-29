# Python 教程

本教程用一组测量值贯穿数值、条件、容器、函数和图形。除多文件示例外，各代码块可以单独保存为 `.py` 文件运行。若在 SHELL 试验，只需逐行输入短表达式。带缩进的语句组在文件中编辑。

**准备**　在计算器上打开 PYTHON，或在 Emu98 的“工具”菜单中打开“程序编辑器”并选择 CASIO Python。文件名可用 `test.py`。见[创建和执行文件](python-files.zh_CN.md)。

- [1. 首次运行](python-intro.zh_CN.md)
  - [1.1. 计算一个时间间隔](python-intro.zh_CN.md#section-1)
  - [1.2. 改变输入](python-intro.zh_CN.md#section-2)
  - [1.3. 练习](python-intro.zh_CN.md#section-3)

- [2. 数值和字符串](python-arithmetic.zh_CN.md)
  - [2.1. 测量周期](python-arithmetic.zh_CN.md#section-1)
  - [2.2. 由数值构造标签](python-arithmetic.zh_CN.md#section-2)
  - [2.3. 练习](python-arithmetic.zh_CN.md#section-3)

- [3. 条件、循环和输入检查](python-decisions.zh_CN.md)
  - [3.1. 筛选数据](python-decisions.zh_CN.md#section-1)
  - [3.2. 输入检查](python-decisions.zh_CN.md#section-2)
  - [3.3. 练习](python-decisions.zh_CN.md#section-3)

- [4. 组织数据](python-data.zh_CN.md)
  - [4.1. 列表与元组](python-data.zh_CN.md#section-1)
  - [4.2. 用字典统计各组频数](python-data.zh_CN.md#section-2)
  - [4.3. 练习](python-data.zh_CN.md#section-3)

- [5. 函数和模块](python-functions.zh_CN.md)
  - [5.1. 给一段计算命名](python-functions.zh_CN.md#section-1)
  - [5.2. 导入计算模块](python-functions.zh_CN.md#section-2)
  - [5.3. 练习](python-functions.zh_CN.md#section-3)

- [6. 绘制测量结果](python-draw.zh_CN.md)
  - [6.1. 选择比例尺](python-draw.zh_CN.md#section-1)
  - [6.2. 检查显示范围](python-draw.zh_CN.md#section-2)
  - [6.3. 练习](python-draw.zh_CN.md#section-3)

**示例中的输入与输出**　在交互记录中，只输入 `>>>` 右侧的内容，按 [[key:EXE]] 执行。没有提示符的行是计算器给出的结果。程序中的 `#` 引出注释。示例用注释标出期望值时，可以省去注释。

<a id="section-1"></a>

## 准备测量数据

每个读数表示一个周期，以毫秒为单位。实验编号从 1 开始，列表下标从 0 开始。即使某个读数不参加计算，也要保留它的原始值，以便在图上辨认。

| 实验编号 | 下标 | 时间（毫秒） | 计入均值 |
| --- | --- | --- | --- |
| 1 | 0 | 1010 | 是 |
| 2 | 1 | 945 | 否 |
| 3 | 2 | 1020 | 是 |
| 4 | 3 | 970 | 是 |

```python
times = [1010, 945, 1020, 970]
print(len(times), sum(times))
print(times[1])
```

第一行应显示 `4 3945`，第二行显示 `945`。第 3 课的筛选条件会排除这一项，余下 3 个周期共 3000 毫秒。若最后得到的平均值是 986.25 毫秒，检查哪些值参加了累加。
