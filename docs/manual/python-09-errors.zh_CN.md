# 9. 异常与控制台输入输出

```text
raise_stmt ::= "raise" [expression]
try_stmt   ::= "try" ":" suite (handler+ ["else" ":" suite] ["finally" ":" suite]
             | "finally" ":" suite)
handler    ::= "except" [expression ["as" name]] ":" suite
```

## 与控制台交互

| 调用 | 结果 |
| --- | --- |
| `print(a, b)` | 默认用空格分隔并在结尾换行 |
| `input("n? ")` | 等待一行输入，返回字符串 |
| `int(s)`　`float(s)` | 从字符串解析整数或浮点数 |
| `str(x)` | 将值转换为字符串 |

## try 语句

try 包含可能失败的操作。按顺序选择第一个匹配的 except。若没有异常则执行可选的 else。离开保护块时执行 finally。用 `raise ValueError("range")` 显式抛出异常。

```python
try:
    n = int(input("n? "))
    print(10 / n)
except ValueError:
    print("Integer required")
except ZeroDivisionError:
    print("Zero")
```

## 常见异常

| 异常 | 优先检查 |
| --- | --- |
| SyntaxError、IndentationError | 冒号、缩进、括号、固件支持的语法 |
| NameError、ImportError | 大小写、赋值顺序、[模块位置](python-10-modules.zh_CN.md) |
| TypeError、ValueError | 实参数量、类型、输入格式和数值范围 |
| IndexError、KeyError | 下标边界和键是否存在 |
| MemoryError | 容器大小、递归深度、模块数量 |

## 异常传播

解释器按顺序检查处理子句，异常类也能匹配其子类。未处理的异常会退出当前调用。处理子句中的空参数 `raise` 再次引发正在处理的异常。受保护的语句体正常结束时执行 `else`，离开整个语句时执行 `finally`。

[目录](python.zh_CN.md)　[‹ 函数定义与调用](python-08-functions.zh_CN.md)　[导入系统 ›](python-10-modules.zh_CN.md)
