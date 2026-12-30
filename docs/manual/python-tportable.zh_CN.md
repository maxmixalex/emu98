# 14. 在电脑与计算器之间共享程序

同一份 `.py` 文件既能由其他程序导入，也可以作为脚本执行。两种用法的区别在于解释器如何设置模块的 `__name__`。

<a id="section-1"></a>

## 14.1. 以脚本方式执行模块

在电脑上，可以用以下方式运行[第七章的模块](python-tmodules.zh_CN.md#section-1)。

```text
python fibo.py <arguments>
```

这项操作将执行模块里的代码，和导入模块一样，但会把 `__name__` 赋值为 `"__main__"`。 可以把下列代码添加到模块末尾：

```text
if __name__ == "__main__":
    import sys
    fib(int(sys.argv[1]))
```

这个文件既能被用作脚本，又能被用作一个可供导入的模块，因为解析命令行参数的那两行代码只有在模块作为“main”文件执行时才会运行：

```text
$ python fibo.py 50
0 1 1 2 3 5 8 13 21 34
```

当这个模块被导入到其它模块时，那两行代码不运行：

```pycon
>>> import fibo
```

<a id="section-2"></a>

## 14.2. 语法和可选模块

解释器在执行文件的第一条语句前先分析整个文件。即使某个分支永远不会执行，其中的表达式也必须符合语法。例如，计算器不接受格式化字符串字面值，把 `f"{value:.2f}"` 放进 `if False:` 的语句体中仍会引发 [`SyntaxError`](python-12-types-exceptions.zh_CN.md#api-SyntaxError)。两边均可使用 `"{:.2f}".format(value)`。

模块在执行到 [`import`](python-10-modules.zh_CN.md#section-1) 语句时才加载。若绘图模块不可用，下面的函数改为打印点的坐标。

```python
def mark(x, y):
    try:
        import casioplot as cp
    except ImportError:
        print("Point", x, y)
    else:
        cp.clear_screen()
        cp.set_pixel(x, y)
        cp.show_screen()

mark(64, 32)
```

这里的 [`try`](python-09-errors.zh_CN.md#section-2) 子句只含导入语句。导入成功后执行 `else` 子句，其中的异常会传给调用者。这样，绘图过程中发生的错误就不会被当成缺少模块来处理。

<a id="section-3"></a>

## 14.3. 程序入口

在电脑上直接执行 `fibo.py` 时，解释器会将 `__name__` 设为 `"__main__"`。这样，放在 `if __name__ == "__main__":` 下的语句只在作为脚本运行时执行，导入模块时则跳过。

在计算器的文件列表中运行 `fibo.py`，解释器按模块名 `"fibo"` 加载它，以上条件为假。[第七章的入口程序](python-tmodules.zh_CN.md#section-4)把调用放在单独的文件中，两边都可以运行这个文件。如果电脑上的程序需要读取磁盘文件，只要为它另写一个入口，仍然可以导入同一个 `fibo` 模块。

<a id="section-4"></a>

## 14.4. 计算与显示

以条形图为例。给定一列非负整数，最长的条占满一行，其余各条按比例缩短。下面的 `widths` 接受非空序列和最大长度，返回每条所占的单位数。单位可以是字符，也可以是像素。

```python
def widths(values, limit):
    largest = max(values)
    if largest == 0:
        return [0] * len(values)
    return [x * limit // largest for x in values]

for width in widths([3, 7, 2, 4], 14):
    print("*" * width)
```

```text
******
**************
****
********
```

`x * limit // largest` 先将比例放大到所需的范围，再舍去不足一个单位的部分。交换乘除顺序会改变结果。例如 `3 // 7 * 14` 得到 0，而 `3 * 14 // 7` 得到 6。当序列中的数全为零时，没有可用的比例尺，函数直接返回相应数目的零。

在黑白屏幕上，可以用 `widths(values, 128)` 取得以像素为单位的宽度，再为每个 `width` 绘制 `range(width)` 中的各列。改变宽度后应从原始数据重新计算。若用上面的字符数作输入，舍去的小数部分便无法恢复。

<a id="section-5"></a>

## 14.5. 源文件的组织

在圆括号、方括号或花括号内可以直接换行。较长的表达式可以在运算符之前断行，函数调用可以将每个实参写在单独一行。使用四个空格表示一级缩进，可以避免制表符在不同编辑器中显示宽度不一致。计算器编辑器接受的文件名和行长见[源文件](python-files.zh_CN.md)。

在 Emu98 的程序编辑器中打开入口文件，按 `F5` 发送项目并开始调试。同名的 `.pyi` 文件可以为编辑器提供类型信息，运行时导入的仍是 `.py` 文件。参阅[模块存根](python-16-types.zh_CN.md#section-4)和[项目发送](python-transfer.zh_CN.md#section-3)。
