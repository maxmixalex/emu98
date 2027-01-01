# 编辑器

![程序编辑器中打开的 AREA.py，第 4 行设有断点](images/program.zh_CN.png)

<a id="section-1"></a>

## 在源码中导航

以下为编辑器内置快捷键，在源码区获得焦点时使用。

| 操作 | 入口 |
| --- | --- |
| 打开光标处符号的参考条目 | F1 |
| [查找与替换](python-17-editor.zh_CN.md#section-7) | Ctrl+F / Ctrl+H |
| 查看补全候选 | Ctrl+Space |
| 定位后一条或前一条诊断 | F8 / Shift+F8 |
| 增加或减少选中行的缩进 | Tab / Shift+Tab |
| 查看签名和当前参数 | 在调用的括号内输入实参 |
| 查看推断类型和文档 | 悬停在名称上 |
| 转到定义 | 按住 Ctrl 单击带下划线的名称，或按 F12 |
| 切换断点 | F9 或单击行号旁的空白 |
| 手动显示参数提示 | Ctrl+Shift+Space |
| 有多个重载时切换签名 | Alt+↑ / Alt+↓ |
| 调整字号 | Ctrl+滚轮 |
| 还原默认字号 | Ctrl+0 |

导入语句决定了成员补全的起点。下例中的 `cp` 是 `casioplot` 的别名。在第二行输入 `cp.` 后，可以从成员中选择 `draw_string`。光标在调用的圆括号内时，签名提示会标出当前实参所对应的形参。

```python
import casioplot as cp
cp.draw_string(2, 3, "A", (0, 0, 0), "large")
cp.show_screen()
```

三个零构成一个实参。第四个实参为颜色，第五个为字号。若把元组换成三个独立的零，虽然数值都在，调用的实参数量已经改变。签名对应外层调用，嵌套括号中的逗号属于内层表达式。

若当前符号没有对应条目，F1 打开语言首页。要查看项目内的定义则用 F12。处理诊断时，先定位最早受影响的语句，查看关联消息。遗漏定界符可能在后续多行引起连带诊断。先修复最早的语法错误，待分析结果更新后再检查余下各项。

<a id="section-2"></a>

## 静态类型和运行值

编辑器使用 Astral ty 分析源码和可见模块。局部变量的类型可能随分支而变化。对于仅在运行时确定的对象，暂停后检查[当前栈帧](python-18-debug.zh_CN.md)。类型提示不会给计算器安装模块。

```python
def read_label(code):
    labels = {1: "A", 2: "B"}
    label = labels.get(code)
    if label is None:
        return "?"
    return label.lower()

print(read_label(1), read_label(3))
```

`labels.get(code)` 可能得到字符串，也可能因为缺少这个键而得到 `None`。鼠标悬停在赋值行的 `label` 上可以查看这两种可能。在 `return label.lower()` 处，前面的分支已经排除了 `None`，可以直接调用字符串的 `lower` 方法。程序的两次调用分别得到 `"a"` 和 `"?"`。

<a id="section-3"></a>

## 配色方案

在 **首选项 -> 编辑器** 中为三种语言分别选择方案。方案管理器读写 `.e98editor` 文件。TextMate 规则可分别指定作用域的前景色和字体样式，例如 `bold`、`italic`。

<a id="section-4"></a>

## 行内类型提示

在 **首选项 -> 编辑器 -> MicroPython** 中启用行内类型提示。在 **配色方案** 中打开当前 MicroPython 方案，设置类型提示的前景、背景和字形。提示随分析结果更新，不参与复制、查找或程序发送。

行内提示用于说明推断结果。例如 `count = 3` 中的 `count` 属于整数，`avg = total / count` 中的 `avg` 通常为浮点数，即使输入的两个整数恰好整除也是如此。把显示的类型抄成 `count: int = 3` 会改变源文件的语法，机内解释器对变量注解的限制见[运行时限制](python-16-types.zh_CN.md#section-3)。

<a id="section-5"></a>

## 模块名补全

`from` 与 `import` 后的候选来自[计算器模块](python-01-files.zh_CN.md)和当前脚本所在目录中的普通 `.py` 文件。分析器可以读取 `.pyi` 声明以推断类型。仅有声明的模块不会成为可发送的依赖。

模块别名决定调用时的写法。执行 `import math as m` 后，在 `m.` 后请求成员补全。执行 `from math import sqrt` 后，可直接键入 `sqrt(`。新模块与入口脚本存入同一目录后，编辑器才能按目录查找相邻文件。若名称在编辑器内可解析而在机内运行失败，对照类型声明和[传输范围](python-10-modules.zh_CN.md#section-4)检查实现文件。

模块候选随当前计算器的库变化。例如，支持 `turtle` 时，输入 `forw` 并选择 `forward`，编辑器会补全函数名，并在文件开头加入 `from turtle import forward`。未加载 ROM 时，补全列表包括所有受支持机型的模块。

同一个名称还可以有多种来源。`from math import sqrt as root` 在当前位置绑定 `root`，它是可以直接调用的函数。`import math as root` 则绑定模块，须写 `root.sqrt(9)`。改变导入方法以后，用 F12 查项目内的定义，或用 F1 查内置函数的参数，可以区分当前名称代表的对象。

<a id="section-6"></a>

## 字体与主题

配色方案管理器可为正文、注释、函数、参数和行内类型提示等分别指定电脑上安装的字体。未指定时继承正文字体。将方案移到缺少某种字体的电脑时，编辑器会选用可用的替代字体。字体选择只影响显示。

`.e98editor` 以 `fontName` 指定字体族，以 `fontStyle` 指定字形。选择内置 Catppuccin 或 Rosé Pine 方案后，可复制为用户方案，再修改其中一类标记来比较效果。

<a id="section-7"></a>

## 查找与替换

按 Ctrl+F 在当前文件中查找，按 Ctrl+H 展开替换栏。用 F3 或 Shift+F3 移到后一处或前一处匹配。在替换框中按 Enter 只替换当前项，按 Ctrl+Alt+Enter 替换全部匹配项。Esc 返回源码区。

查找栏可以切换大小写匹配、全字匹配和正则表达式。要把 `sample_12`、`sample_37` 等名称分别改成 `reading_12`、`reading_37`，启用正则表达式，在查找框中输入 `sample_([0-9]+)`，替换框中输入 `reading_$1`。`$1` 取本次匹配中第一对圆括号捕获的文字。
