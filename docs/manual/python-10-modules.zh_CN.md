# 10. 导入系统

[CASIO Python](python.zh_CN.md) » 10. 导入系统　|　[上一页](python-09-errors.zh_CN.md)　|　[下一页](python-11-builtins.zh_CN.md)

```text
import_stmt ::= "import" module ["as" name] ("," module ["as" name])*
              | "from" module "import" ("*" | names | "(" names [","] ")")
names       ::= name ["as" name] ("," name ["as" name])*
```

## 10.1. import 与 from

模块名省略 `.py`。首次导入时执行模块顶层语句。模块可能被缓存，再次导入时定义可被复用。避免使用 math 等内置模块名作为文件名。

| 语句 | 调用方式 |
| --- | --- |
| `import arith` | `arith.twice(3)` |
| `import arith as a` | `a.twice(3)` |
| `from arith import twice` | `twice(3)` |
| `from arith import twice as f` | `f(3)` |

## 10.2. 模块的初始化

在计算器的文件列表中运行脚本会以模块名执行脚本。例如，运行 `main.py` 时，`__name__` 为 `"main"`。执行到函数定义时创建函数，执行到调用表达式时才进入函数体。仅在 `__name__ == "__main__"` 时调用的入口在此环境中不会运行。

`from m import x` 在导入方创建绑定。此后对 `m.x` 重新赋值不会更新该绑定。循环导入可能在另一个模块完成初始化之前访问它的属性。

## 10.3. 两个文件的项目

将以下两个文件放在同一目录。先保存 **arith.py**。

```python
def twice(x):
    return 2 * x
```

用 **main.py** 作为入口，按 F5，输出 42。

```python
from arith import twice
print(twice(21))
```

## 10.4. F5 如何收集依赖

**查找范围**　从本地脚本启动时，检查同一目录中的普通 .py 文件，跳过符号链接。从计算器打开时，查找存储闪存根目录里的模块。文件名匹配不区分大小写。

**递归规则**　从入口出发，沿源码中写出的 import 和 from 逐层查找。函数或条件分支内的导入也会计入。每个文件只发送一次。循环引用能结束收集，但仍可能在运行时报错。覆盖已有内容前核对清单。

**边界**　收集过程不执行脚本。运行时拼出的模块名、包目录和桌面安装的软件包不会自动发送。未匹配到文件的名称留给 ROM 的导入器处理。

**参见**　[调试器](python-18-debug.zh_CN.md)说明如何在两个模块之间单步执行。

[CASIO Python](python.zh_CN.md) » 10. 导入系统　|　[上一页](python-09-errors.zh_CN.md)　|　[下一页](python-11-builtins.zh_CN.md)
