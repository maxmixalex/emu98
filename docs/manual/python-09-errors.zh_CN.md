# 9. 异常

[CASIO Python](python.zh_CN.md) » [语言参考](python-language.zh_CN.md) » 9. 异常  |  [上一页](python-08-functions.zh_CN.md)  |  [下一页](python-10-modules.zh_CN.md)

```text
raise_stmt ::= "raise" [expression]
try_stmt   ::= "try" ":" suite (handler+ ["else" ":" suite] ["finally" ":" suite]
             | "finally" ":" suite)
handler    ::= "except" [expression ["as" name]] ":" suite
```

## 9.1. 引发异常

`raise` 后可指定异常实例或异常类。省略表达式时重新引发当前处理的异常。语法错误在编译代码块时发生，同一代码块中的处理器没有机会执行。

## 9.2. try 语句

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

## 9.3. 异常传播

解释器按顺序检查处理子句，异常类也能匹配其子类。未处理的异常会退出当前调用。处理子句中的空参数 `raise` 再次引发正在处理的异常。受保护的语句体正常结束时执行 `else`，离开整个语句时执行 `finally`。

## 9.4. 异常处理器的选择

解释器依次尝试各个 `except` 子句。第一个匹配异常类型或其基类的子句处理异常。处理器内部新引发的异常由外层处理器接收。`else` 只在受保护的语句组正常执行到底时运行。

```python
def read_number(text):
    try:
        x = int(text)
    except ValueError:
        return None
    else:
        return x * x

print(read_number("7"), read_number("?"))  # 49 None
```

**参见**　[内置异常](python-12-types-exceptions.zh_CN.md)按异常类型列出触发条件。

## 9.5. 清理和控制流

若 `try` 中的语句执行 `return`，先求返回表达式的值，再执行 `finally`，最后把保存的值交给调用方。清理子句中的新异常会阻止原来的返回。

```python
def result(log):
    try:
        log.append("work")
        return len(log)
    finally:
        log.append("end")

events = []
print(result(events))  # 1
print(events)          # ['work', 'end']
```

## 9.6. 阅读异常信息

先看最后一行的异常类型。`TypeError` 常见于操作数类型不适用或传参数量不正确，`ValueError` 则表示类型可以接受而具体值不合要求。再向上找实际执行该操作的文件和行号。若问题来自调用者传入的数据，沿调用栈回到给实参赋值的位置。
