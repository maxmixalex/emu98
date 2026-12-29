# 计算器与 Emu98 的使用

[CASIO Python](python.zh_CN.md) » 计算器与 Emu98 的使用  |  [上一页](python-draw.zh_CN.md)  |  [下一页](python-files.zh_CN.md)

在机内文件列表中运行程序，或在 Emu98 中将本地源码发送至存储闪存。两种方式都由当前 ROM 中的解释器执行。编辑器的静态分析在电脑上完成。

## 工作位置

| 位置 | 内容 | 保留期限 |
| --- | --- | --- |
| 电脑目录 | 入口、模块和可选的 `.pyi` 声明 | 保存到磁盘后保留 |
| 存储闪存 | 计算器可读取的 `.py` 文件 | 退出 PYTHON 后仍保留 |
| SHELL | 名称、函数、已导入模块 | 离开 SHELL 时清除 |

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
