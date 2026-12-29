# 计算器与 Emu98 的使用

在机内文件列表中运行程序，或在 Emu98 中将本地源码发送至存储闪存。两种方式都由当前 ROM 中的解释器执行。编辑器的静态分析在电脑上完成。

<a id="section-1"></a>

## 工作位置

| 位置 | 内容 | 保留期限 |
| --- | --- | --- |
| 电脑目录 | 入口、模块和可选的 `.pyi` 声明 | 保存到磁盘后保留 |
| 存储闪存 | 计算器可读取的 `.py` 文件 | 退出 PYTHON 后仍保留 |
| SHELL | 名称、函数、已导入模块 | 离开 SHELL 时清除 |

保存、传输和导入是三个独立操作。假设 `main.py` 输出 `arith.twice(5)`。在电脑上修改并保存 `arith.py` 后，下次传输将采用新实现。此时存储闪存中的副本仍保留原算法。即使随后替换了这个文件，SHELL 中已加载的函数仍会执行旧的函数体。

| 目标 | 操作 | 检查结果 |
| --- | --- | --- |
| 检查公式 | 在 SHELL 输入一个表达式 | 表达式的值 |
| 运行已有文件 | 在文件列表选择 RUN | 输出或异常报告的末行 |
| 测试本地项目 | 保存模块，在入口文件按 F5 | 传输所选文件及调试器首次暂停位置 |
| 保留机内改动 | 打开存储闪存内的文件并另存为 | 电脑上的独立副本 |

要使每次运行的初始条件一致，从新 SHELL 开始，由入口文件自行建立所需的名称。在提示符下预先输入 `import math` 会使单独的表达式可以求值，容易漏掉脚本中缺少的导入语句。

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

- [调试器](python-18-debug.zh_CN.md)
  - [启动和控制](python-18-debug.zh_CN.md#section-1)
  - [检查调用栈](python-18-debug.zh_CN.md#section-2)
  - [定位跨文件错误](python-18-debug.zh_CN.md#section-3)
