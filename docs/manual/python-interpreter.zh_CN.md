# 2. 使用 Python 的解释器

<a id="section-1"></a>

## 2.1. 唤出解释器

从主菜单选择 PYTHON。解释器可以从键盘交互式地读取并执行命令，也可以读取并执行文件中的脚本。要输入命令，在文件列表按 [[key:F4]] (SHELL)。要执行脚本，先在列表中选中文件，按 [[key:F1]] (RUN)。

<a id="section-2"></a>

## 2.2. 交互模式

从键盘读取并执行命令时，解释器在*交互模式*下运行。解释器显示*主提示符*，等待输入下一条命令。主提示符通常用三个大于号 (`>>>`) 表示。按 [[key:EXE]] 提交当前行。

```pycon
>>> the_world_is_flat = True
>>> if the_world_is_flat: print("Be careful not to fall off!")
Be careful not to fall off!
```

解释器记住了第一行中赋给 `the_world_is_flat` 的值。在同一会话中，可以重新给它赋值，再执行刚才的 [`if`](python-07-flow.zh_CN.md#section-1) 语句。

```pycon
>>> the_world_is_flat = False
>>> if the_world_is_flat: print("Be careful not to fall off!")
```

现在条件为假，解释器不执行 [`print`](python-11-builtins.zh_CN.md#api-print)，直接显示下一个提示符。用 [[key:UP]] 或 [[key:DOWN]] 选中历史行，按 [[key:EXE]] 将它复制到输入位置。历史记录包括输入和输出。

<a id="section-3"></a>

## 2.3. 从文件执行脚本

输入多行结构的语句时，要用连续行。以 [`if`](python-07-flow.zh_CN.md#section-1) 为例：

```python
the_world_is_flat = True
if the_world_is_flat:
    print("Be careful not to fall off!")
```

```text
Be careful not to fall off!
```

在计算器上，可以把上面的三行写进一个文件。按 [[key:EXIT]] 返回文件列表，按 [[key:F3]] (NEW) 创建 `world.py`。输入源码后，在编辑器按 [[key:F2]] (RUN)。输出显示在 SHELL 中。此时还可以输入 `the_world_is_flat` 查看它的值。

程序执行完毕后，解释器回到提示符。在程序运行时按 [[key:AC/ON]] 可以中断执行，引发 [`KeyboardInterrupt`](python-12-types-exceptions.zh_CN.md#api-KeyboardInterrupt)。如果程序没有处理这个异常，解释器将显示异常信息并返回提示符。

退出 SHELL 会清除当前会话中的对象与名称绑定。再次进入时，旧的输入和输出可能仍在历史记录中，但需要重新导入模块、定义变量。程序文件应自行导入所需的模块。详见[交互式 SHELL](python-shell.zh_CN.md)。

<a id="section-4"></a>

## 2.4. 源文件的字符编码

默认情况下，Python 源码文件的编码是 UTF-8。在计算器上，程序的内容还应限制在 ASCII 字符集内，包括注释和字符串字面值。机内编辑器把制表符转换成两个空格。

机内编辑器对行数和行长的限制与解释器可用的内存相互独立。某些文件可以从文件列表运行，却无法在计算器上编辑。参阅[文件交换](python-transfer.zh_CN.md)和[创建文件](python-files.zh_CN.md)。
