# 16. 注解与静态分析

## 函数注解

固件接受形参与返回值注解。调用函数时，解释器不强制检查这些类型。编辑器将当前缓冲区和相邻模块交给 Astral ty 分析。省略返回值注解时，分析器根据可达的返回表达式推断结果类型。

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

两个形参都是整数，因此返回值与 `value` 的推断类型均为 `int`。在**设置 → 编辑器配色方案**中开启行内类型提示即可查看。提示不占源码位置，也不会写入文件。

## Literal

`typing.Literal[value, …]` 把类型限定为一组值，仅供桌面类型检查器使用。第 1 章列出的六份 GIII 系统执行 `import typing` 均会引发 `ImportError`。编辑器可以分析带有 Literal 的本地类型存根，也可直接使用内置的 `casioplot` 声明。

例如，`draw_string` 的字号参数接受 `"medium"` 与 `"large"`。补全该实参时只插入字符串，无需导入 typing。

```python
import casioplot as cp
cp.draw_string(1, 1, "A", (0, 0, 0), "medium")
cp.show_screen()
```

## 运行时限制

实测解释器会对变量注解 `count: int = 0` 引发 `SyntaxError`，可使用 `count = 0`。`from __future__ import annotations` 依赖计算器未提供的模块。发送程序时保留源文件中的导入语句。

[目录](python.zh_CN.md)　[‹ Graph 35+E II 扩展绘图库](python-15-graph.zh_CN.md)　[编辑与导航 ›](python-17-editor.zh_CN.md)
