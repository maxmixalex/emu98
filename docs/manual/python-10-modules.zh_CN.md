# 10. 导入系统

```text
import_stmt ::= "import" module ["as" name] ("," module ["as" name])*
              | "from" module "import" ("*" | names | "(" names [","] ")")
names       ::= name ["as" name] ("," name ["as" name])*
```

## import 与 from

模块名省略 `.py`。首次导入时执行模块顶层语句。模块可能被缓存，再次导入时定义可被复用。避免使用 math 等内置模块名作为文件名。

| 语句 | 调用方式 |
| --- | --- |
| `import arith` | `arith.twice(3)` |
| `import arith as a` | `a.twice(3)` |
| `from arith import twice` | `twice(3)` |
| `from arith import twice as f` | `f(3)` |

## 两个文件的项目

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

## F5 如何收集依赖

**查找范围**　从本地脚本启动时，检查同一目录中的普通 .py 文件，跳过符号链接。从计算器打开时，查找存储闪存根目录里的模块。文件名匹配不区分大小写。

**递归规则**　从入口出发，沿源码中写出的 import 和 from 逐层查找。函数或条件分支内的导入也会计入。每个文件只发送一次。循环引用能结束收集，但仍可能在运行时报错。覆盖已有内容前核对清单。

**边界**　收集过程不执行脚本。运行时拼出的模块名、包目录和桌面安装的软件包不会自动发送。未匹配到文件的名称留给 ROM 的导入器处理。

[目录](python.zh_CN.md)　[‹ 异常与控制台输入输出](python-09-errors.zh_CN.md)　[内置函数 ›](python-11-builtins.zh_CN.md)
