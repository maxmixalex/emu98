# Emu98 中 Python 的使用

在机内文件列表中运行程序，或在 Emu98 中将本地源码发送至存储闪存。两种方式都由当前 ROM 中的解释器执行。编辑器的静态分析在电脑上完成。

<a id="section-1"></a>

## 工作位置

| 位置 | 内容 | 保留期限 |
| --- | --- | --- |
| 电脑目录 | 入口、模块和可选的 `.pyi` 声明 | 保存到磁盘后保留 |
| 存储闪存 | 计算器可读取的 `.py` 文件 | 退出 PYTHON 后仍保留 |
| SHELL | 名称、函数、已导入模块 | 离开 SHELL 时清除 |

保存、传输和导入是三个独立操作。假设 `main.py` 输出 `arith.twice(5)`。在电脑上修改并保存 `arith.py` 后，下次传输将采用新实现。此时存储闪存中的副本仍保留原算法。即使随后替换了这个文件，SHELL 中已加载的函数仍会执行旧的函数体。

| 工作 | 从哪里开始 | 可以取得的内容 |
| --- | --- | --- |
| 计算表达式 | 在文件列表按 [[key:F4]] (SHELL) | 表达式的值和本次会话中的名称 |
| 运行机内文件 | 在文件列表选定文件，按 [[key:F1]] (RUN) | 脚本输出和运行后可交互使用的 SHELL |
| 调试本地项目 | 在电脑上保存模块，在入口文件按 F5 | 入口与模块中的断点、调用栈和局部变量 |
| 保留机内修改 | 从存储管理打开机内文件，再另存为 | 一份独立的电脑端源文件 |

例如，先在 SHELL 中执行 `import math`，再求 `math.sqrt(9)`，可以得到 `3.0`。若只将后一行保存到文件中，换一个会话再运行就没有 `math` 这个名称。自成一体的脚本要包括所用的导入语句和必要的初值。这样无论从文件列表启动，还是从电脑端发送后调试，计算所用的名称都来自同一份程序。

<a id="section-2"></a>

## 操作说明

- [创建和执行文件](python-files.zh_CN.md)
  - [创建文件](python-files.zh_CN.md#section-1)
  - [编辑与保存](python-files.zh_CN.md#section-2)
  - [运行和定位错误](python-files.zh_CN.md#section-3)

- [使用交互式 SHELL](python-shell.zh_CN.md)
  - [启动和退出](python-shell.zh_CN.md#section-1)
  - [历史记录和堆](python-shell.zh_CN.md#section-2)
  - [中断运行](python-shell.zh_CN.md#section-3)

- [文件交换和项目部署](python-transfer.zh_CN.md)
  - [文件格式](python-transfer.zh_CN.md#section-1)
  - [放置模块](python-transfer.zh_CN.md#section-2)
  - [从电脑发送项目](python-transfer.zh_CN.md#section-3)

- [编辑器](python-17-editor.zh_CN.md)
  - [在源码中导航](python-17-editor.zh_CN.md#section-1)
  - [静态类型和运行值](python-17-editor.zh_CN.md#section-2)
  - [配色方案](python-17-editor.zh_CN.md#section-3)
  - [行内类型提示](python-17-editor.zh_CN.md#section-4)
  - [模块名补全](python-17-editor.zh_CN.md#section-5)
  - [字体与主题](python-17-editor.zh_CN.md#section-6)
  - [查找与替换](python-17-editor.zh_CN.md#section-7)

- [调试器](python-18-debug.zh_CN.md)
  - [启动和控制](python-18-debug.zh_CN.md#section-1)
  - [检查调用栈](python-18-debug.zh_CN.md#section-2)
  - [定位跨文件错误](python-18-debug.zh_CN.md#section-3)
  - [条件断点](python-18-debug.zh_CN.md#section-4)

- [计算器编程实例](python-recipes.zh_CN.md)
- [类型标注](python-16-types.zh_CN.md)
  - [函数标注](python-16-types.zh_CN.md#section-1)
  - [Literal](python-16-types.zh_CN.md#section-2)
  - [运行时限制](python-16-types.zh_CN.md#section-3)
  - [模块存根](python-16-types.zh_CN.md#section-4)

- [版本与兼容性](python-versions.zh_CN.md)
  - [可用模块](python-versions.zh_CN.md#section-1)
  - [从桌面 Python 移植](python-versions.zh_CN.md#section-2)
  - [选择兼容的入口](python-versions.zh_CN.md#section-3)
  - [文档来源](python-versions.zh_CN.md#section-4)
