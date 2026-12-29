# 类型标注

[CASIO Python](python.zh_CN.md) » 类型标注  |  [上一页](python-grammar.zh_CN.md)  |  [下一页](python-howto.zh_CN.md)

## 函数注解

固件接受形参与返回值注解。调用函数时，解释器不强制检查这些类型。编辑器将当前缓冲区和相邻模块交给 Astral ty 分析。省略返回值注解时，分析器根据可达的返回表达式推断结果类型。

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

两个形参都是整数，因此返回值与 `value` 的推断类型均为 `int`。在**设置 → 编辑器**中开启行内类型提示即可查看。提示不占源码位置，也不会写入文件。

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

## 模块存根

设 `scale.py` 中的函数把一项读数乘以系数。机内可执行文件可以只包含实现。

```python
def convert(reading, factor):
    return reading * factor
```

在电脑同一目录建立 `scale.pyi`，只写用于分析的签名。下面是声明文件的内容，不要用它覆盖 `scale.py`。

```text
def convert(reading: float, factor: float) -> float: ...
```

当声明和实际返回值不同，补全和悬停可能沿用已经过时的声明。修改参数或返回约定时更新两个文件。在计算器端缺少 `scale.py` 时，只有存根无法满足 `import scale`。
