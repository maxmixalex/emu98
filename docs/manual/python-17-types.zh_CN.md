# 编辑器类型参考

## 返回类型

编辑器把当前缓冲区和可解析的同目录模块交给 Astral ty。函数已有返回注解时使用注解，否则分析可达的返回语句。将鼠标移到函数名上查看签名。在参数列表中按 **Ctrl+Shift+Space** 显示签名，加粗部分是当前形参。

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

两个操作数都是 int，结果为 int。若只写 `def add(x, y)`，加法可能连接字符串或相加数字，此时无法仅从函数体确定返回类型。`Unknown` 表示缺少静态信息。实际值见[调试器](python-13-debug.zh_CN.md)。

## Literal

`typing.Literal[value, …]`

限定分析时允许的常量集合。`Literal["small", "large"]` 允许两个字符串值，`str` 则接受任意字符串。注解本身不在运行时检查实参。

```python
from typing import Literal

def choose(mode: Literal["graph", "table"]):
    return mode == "graph"

choose("table")
```

**编辑器示例**　在 choose 的左括号后输入引号，候选为 graph 和 table。Tab 接受当前值。补全未导入的 Literal 时，同时插入导入语句。一次撤销可去掉这两项修改。

## 计算器上运行

桌面分析器认识 typing。若 ROM 没有此模块，导入会引发 ImportError。发送前可以删除该导入和注解，改为在函数体内检查值。下面的版本保留输入检查，也能拒绝变量传来的无效值。

```python
def choose(mode):
    if mode not in ("graph", "table"):
        raise ValueError("mode")
    return mode == "graph"

print(choose("table"))  # False
```

使用 [casioplot](python-11-plot.zh_CN.md) 的 `draw_string` 时，编辑器内置的接口声明已经限定 size 的候选值，用户脚本无须导入 typing。

[返回语言参考](python.zh_CN.md)
