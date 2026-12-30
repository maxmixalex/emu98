# 函数式编程指南

本文介绍 Python 程序中的函数式风格。我们先简要介绍函数式编程的概念，然后再看迭代器、生成器、列表推导式，以及处理迭代器的内置函数。

<a id="section-1"></a>

## 概述

一些语言的设计者选择强调一种特定的编程方式。这通常会让以不同的方式来编写程序变得困难。其他多范式语言则支持几种不同的编程方式。Lisp，C++ 和 Python 都是多范式语言；使用这些语言，你可以编写主要为过程式，面向对象或者函数式的程序和函数库。在大型程序中，不同的部分可能会采用不同的方式编写；比如 GUI 可能是面向对象的而处理逻辑则是过程式或者函数式。

在函数式程序里，输入会流经一系列函数。每个函数接受输入并输出结果。函数式风格反对使用带有副作用的函数，这些副作用会修改内部状态，或者引起一些无法体现在函数的返回值中的变化。完全不产生副作用的函数被称作“纯函数”。消除副作用意味着不能使用随程序运行而更新的数据结构；每个函数的输出必须只依赖于输入。

有些语言对函数的纯粹性要求非常严格，甚至没有诸如 `a=3` 或 `c = a + b` 之类的赋值语句，但很难避免所有的副作用，如打印到屏幕上或写到磁盘文件之类的副作用。桌面 Python 中的另一个例子是调用 [`print()`](python-11-builtins.zh_CN.md#api-print) 或 `time.sleep()` 函数，它们都不会返回有用的值。这两个函数被调用只是为了它们的副作用，即向屏幕发送一些文本或暂停执行一秒钟。

函数式风格的 Python 程序并不会极端到消除所有 I/O 或者赋值的程度；相反，他们会提供像函数式一样的接口，但会在内部使用非函数式的特性。比如，函数的实现仍然会使用局部变量，但不会修改全局变量或者有其他副作用。

函数式编程可以被认为是面向对象编程的对立面。对象就像是颗小胶囊，包裹着内部状态和随之而来的能让你修改这个内部状态的一组调用方法，以及由正确的状态变化所构成的程序。函数式编程希望尽可能地消除状态变化，只和流经函数的数据打交道。在 Python 里你可以把两种编程方式结合起来，在你的应用（电子邮件信息，事务处理）中编写接受和返回对象实例的函数。

<a id="section-2"></a>

## 模块化

函数式编程的一个更实用的优点是，它强制你把问题分解成小的方面。因此程序会更加模块化。相对于一个进行了复杂变换的大型函数，一个小的函数更明确，更易于编写，也更易于阅读和检查错误。

<a id="section-3"></a>

## 易于调试和测试

测试和调试函数式程序相对来说更容易。

调试很简单是因为函数通常都很小而且清晰明确。当程序无法工作的时候，每个函数都是一个可以检查数据是否正确的接入点。你可以通过查看中间输入和输出迅速找到出错的函数。

测试更容易是因为每个函数都是单元测试的潜在目标。在执行测试前，函数并不依赖于需要重现的系统状态；相反，你只需要给出正确的输入，然后检查输出是否和期望的结果一致。

<a id="section-4"></a>

## 组合性

当你编写函数式风格的程序时，你会写出很多带有不同输入和输出的函数。其中一些不可避免地会局限于特定的应用，但其他的却可以广泛的用在程序中。举例来说，一个接受文件夹目录返回所有文件夹中的 XML 文件的函数；或是一个接受文件名，然后返回文件内容的函数，都可以应用在很多不同的场合。

久而久之你会形成一个个人工具库。通常你可以重新组织已有的函数来组成新的程序，然后为当前的工作写一些特殊的函数。

<a id="section-5"></a>

## 迭代器

我会从 Python 的一个语言特性，编写函数式风格程序的重要基石开始说起：迭代器。

迭代器是一个表示数据流的对象；这个对象每次只返回一个元素。Python 迭代器必须支持 `__next__()` 方法；这个方法不接受参数，并总是返回数据流中的下一个元素。如果数据流中没有元素，`__next__()` 会抛出 [`StopIteration`](python-12-types-exceptions.zh_CN.md#api-StopIteration) 异常。迭代器未必是有限的；完全有理由构造一个输出无限数据流的迭代器。

内置的 [`iter()`](python-11-builtins.zh_CN.md#api-iter) 函数接受任意对象并试图返回一个迭代器来输出对象的内容或元素，并会在对象不支持迭代的时候抛出 [`TypeError`](python-12-types-exceptions.zh_CN.md#api-TypeError) 异常。Python 有几种内置数据类型支持迭代，最常见的就是列表和字典。如果一个对象能生成迭代器，那么它就会被称作 iterable。

你可以手动试验迭代器的接口。

```pycon
>>> L = [1, 2, 3]
>>> it = iter(L)
>>> next(it)
1
>>> next(it)
2
>>> next(it)
3
>>> next(it)
StopIteration
```

Python 有不少要求使用可迭代的对象的地方，其中最重要的就是 `for` 语句。在语句 `for X in Y` 中，Y 要么自身是一个迭代器，要么能够由 [`iter()`](python-11-builtins.zh_CN.md#api-iter) 创建一个迭代器。以下两种写法是等价的。

```text
for i in iter(obj):
    print(i)

for i in obj:
    print(i)
```

可以用 [`list()`](python-11-builtins.zh_CN.md#api-list) 或 [`tuple()`](python-11-builtins.zh_CN.md#api-tuple) 这样的构造函数把迭代器具体化成列表或元组。

```pycon
>>> L = [1, 2, 3]
>>> iterator = iter(L)
>>> t = tuple(iterator)
>>> t
(1, 2, 3)
```

序列的解压操作也支持迭代器：如果你知道一个迭代器能够返回 N 个元素，你可以把他们解压到有 N 个元素的元组。

```pycon
>>> L = [1, 2, 3]
>>> iterator = iter(L)
>>> a, b, c = iterator
>>> a, b, c
(1, 2, 3)
```

像 [`max()`](python-11-builtins.zh_CN.md#api-max) 和 [`min()`](python-11-builtins.zh_CN.md#api-min) 这样的内置函数可以接受单个迭代器参数，然后返回其中最大或者最小的元素。`"in"` 和 `"not in"` 操作也支持迭代器：如果能够在迭代器 iterator 返回的数据流中找到 X 的话，则 `X in iterator` 为真。很显然，如果迭代器是无限的，这么做你就会遇到问题；[`max()`](python-11-builtins.zh_CN.md#api-max) 和 [`min()`](python-11-builtins.zh_CN.md#api-min) 永远也不会返回；如果元素 X 也不出现在数据流中，`"in"` 和 `"not in"` 操作同样也永远不会返回。

注意你只能在迭代器中顺序前进；没有获取前一个元素的方法，除非重置迭代器，或者重新复制一份。迭代器对象可以提供这些额外的功能，但迭代器协议只明确了 `__next__()` 方法。函数可能因此而耗尽迭代器的输出，如果你要对同样的数据流做不同的操作，你必须重新创建一个迭代器。

<a id="section-6"></a>

## 生成器表达式和列表推导式

迭代器的输出有两个很常见的使用方式，1) 对每一个元素执行操作，2) 选择一个符合条件的元素子集。比如，给定一个字符串列表，你可能想去掉每个字符串尾部的空白字符，或是选出所有包含给定子串的字符串。

列表推导式和生成器表达式 (简写："listcomp" 和 "genexp") 让这些操作更加简明，这个形式借鉴自函数式编程语言 Haskell。你可以用以下代码去掉字符串流中每一行首尾的空白符。

```pycon
>>> line_list = ['  line 1\n', 'line 2  \n', ' \n', '']

>>> # 生成器表达式 -- 返回迭代器
>>> stripped_iter = (line.strip() for line in line_list)

>>> # 列表推导式 -- 返回列表
>>> stripped_list = [line.strip() for line in line_list]
```

你可以加上条件语句 `"if"` 来选取特定的元素。

```pycon
>>> stripped_list = [line.strip() for line in line_list
...                  if line != ""]
```

通过列表推导式，你会获得一个 Python 列表。`stripped_list` 就是一个包含所有结果行的列表，并不是迭代器。 生成器表达式会返回一个迭代器，它在必要的时候计算结果，避免一次性生成所有的值。这意味着，如果迭代器返回一个无限数据流或者大量的数据，列表推导式就不太好用了。这种情况下生成器表达式会更受青睐。

生成器表达式两边使用圆括号 ("()")，而列表推导式则使用方括号 ("[]")。一般的生成器表达式具有以下形式。

```text
( expression for expr in sequence1
             if condition1
             for expr2 in sequence2
             if condition2
             for expr3 in sequence3
             if condition3
             ...
             for exprN in sequenceN
             if conditionN )
```

再次说明，列表推导式只有两边的括号不一样（方括号而不是圆括号）。

生成的输出的各个元素将是 `expression` 的连续取值。其中 `if` 语句是可选的；如果给定的话 `expression` 只会在符合条件时计算并加入到结果中。

生成器表达式总是写在圆括号里面，不过也可以算上调用函数时用的括号。如果你想即时创建一个传递给函数的迭代器，可以这么写。

```text
obj_total = sum(obj.count for obj in list_all_objects())
```

其中 `for...in` 语句包含了将要遍历的序列。这些序列并不必须同样长，因为它们会从左往右开始遍历，而 **不是** 同时执行。对每个 `sequence1` 中的元素，`sequence2` 会从头开始遍历。`sequence3` 会对每个 `sequence1` 和 `sequence2` 的元素对开始遍历。

换句话说，列表推导式或生成器表达式是和下面的 Python 代码等价。

```text
for expr1 in sequence1:
    if not (condition1):
        continue   # 跳过此元素
    for expr2 in sequence2:
        if not (condition2):
            continue   # 跳过此元素
        ...
        for exprN in sequenceN:
            if not (conditionN):
                continue   # 跳过此元素

            # 输出表达式的值。
```

这说明，如果有多个 `for...in` 语句而没有 `if` 语句，输出结果的长度就是所有序列长度的乘积。如果你的两个列表长度为 3，那么输出的列表长度就是 9。

```pycon
>>> seq1 = 'abc'
>>> seq2 = (1, 2, 3)
>>> [(x, y) for x in seq1 for y in seq2]
[('a', 1), ('a', 2), ('a', 3),
 ('b', 1), ('b', 2), ('b', 3),
 ('c', 1), ('c', 2), ('c', 3)]
```

为了不让 Python 语法变得含糊，如果 `expression` 会生成元组，那这个元组必须要用括号括起来。下面第一个列表推导式语法错误，第二个则是正确的。

```text
[x, y for x in seq1 for y in seq2]
[(x, y) for x in seq1 for y in seq2]
```

<a id="section-7"></a>

## 生成器

生成器是一类用来简化编写迭代器工作的特殊函数。普通的函数计算并返回一个值，而生成器返回一个能返回数据流的迭代器。

毫无疑问，你已经对如何在 Python 和 C 中调用普通函数很熟悉了，这时候函数会获得一个创建局部变量的私有命名空间。当函数到达 `return` 表达式时，局部变量会被销毁然后把返回给调用者。之后调用同样的函数时会创建一个新的私有命名空间和一组全新的局部变量。但是，如果在退出一个函数时不扔掉局部变量会如何呢？如果稍后你能够从退出函数的地方重新恢复又如何呢？这就是生成器所提供的；它们可以被看作可恢复的函数。

这里有简单的生成器函数示例。

```pycon
>>> def generate_ints(N):
...    for i in range(N):
...        yield i
```

任何包含了 `yield` 关键字的函数都是生成器函数；Python 的 bytecode 编译器会在编译的时候检测到并因此而特殊处理。

当你调用一个生成器函数，它并不会返回单独的值，而是返回一个支持生成器协议的生成器对象。当执行 `yield` 表达式时，生成器会输出 `i` 的值，就像 `return` 表达式一样。`yield` 和 `return` 最大的区别在于，到达 `yield` 的时候生成器的执行状态会挂起并保留局部变量。在下一次调用生成器 `__next__()` 方法的时候，函数会恢复执行。

这里有一个 `generate_ints()` 生成器的示例。

```pycon
>>> gen = generate_ints(3)
>>> gen
<generator object generate_ints at ...>
>>> next(gen)
0
>>> next(gen)
1
>>> next(gen)
2
>>> next(gen)
Traceback (most recent call last):
  File "stdin", line 1, in <module>
  File "stdin", line 2, in generate_ints
StopIteration
```

同样，你可以写出 `for i in generate_ints(5)`，或者 `a, b, c = generate_ints(3)`。

在生成器函数里面，`return value` 会触发从 `__next__()` 方法抛出 `StopIteration(value)` 异常。一旦抛出这个异常，或者函数结束，处理数据的过程就会停止，生成器也不会再生成新的值。

你可以手动编写自己的类来达到生成器的效果，把生成器的所有局部变量作为实例的成员变量存储起来。比如，可以这么返回一个整数列表：把 `self.count` 设为 0，然后通过 `__next__()` 方法增加并返回 `self.count`。 然而，对于一个中等复杂程度的生成器，写出一个相应的类可能会相当繁杂。

<a id="section-8"></a>

## 内置函数

我们可以看看迭代器常常用到的函数的更多细节。

`map(f, iterA, iterB, ...)` 返回一个迭代器，它依次产生 `f(iterA[0], iterB[0], ...)`、`f(iterA[1], iterB[1], ...)` 等等。

```pycon
>>> def upper(s):
...     return s.upper()
```

你当然也可以用列表推导式达到同样的效果。

```pycon
>>> list(map(upper, ['sentence', 'fragment']))
['SENTENCE', 'FRAGMENT']
>>> [upper(s) for s in ['sentence', 'fragment']]
['SENTENCE', 'FRAGMENT']
```

`sorted(iterable, key=None, reverse=False)` 会将 iterable 中的元素收集到一个列表中，然后排序并返回结果。其中 *key* 和 *reverse* 参数会传递给所创建列表的 `sort()` 方法。

有关排序的详细讨论，见[排序技巧](python-sorting.zh_CN.md)。

内置函数 `any(iter)` 和 `all(iter)` 会查看一个可迭代对象内容的逻辑值。[`any()`](python-11-builtins.zh_CN.md#api-any) 在可迭代对象中任意一个元素为真时返回 [`True`](python-12-constants.zh_CN.md#api-True)，而 [`all()`](python-11-builtins.zh_CN.md#api-all) 在所有元素为真时返回 [`True`](python-12-constants.zh_CN.md#api-True)。

```pycon
>>> any([0, 1, 0])
True
>>> any([0, 0, 0])
False
>>> any([1, 1, 1])
True
>>> all([0, 1, 0])
False
>>> all([0, 0, 0])
False
>>> all([1, 1, 1])
True
```

`zip(iterA, iterB, ...)` 从每个可迭代对象中选取单个元素组成元组并返回。

```text
zip(['a', 'b', 'c'], (1, 2, 3)) =>
  ('a', 1), ('b', 2), ('c', 3)
```

它不会在返回之前就耗尽输入的迭代器，在内存里构造出一个列表。返回的是一个迭代器，只有在你请求下一个元素时，才构造下一个元组。

这个迭代器设计用于长度相同的可迭代对象。如果可迭代对象的长度不一致，返回的数据流的长度会和最短的可迭代对象相同。

```text
zip(['a', 'b'], (1, 2, 3)) =>
  ('a', 1), ('b', 2)
```

然而，你应该避免这种情况，因为所有从更长的迭代器中取出的元素都会被丢弃。这意味着之后你也无法冒着跳过被丢弃元素的风险来继续使用这个迭代器。

<a id="section-9"></a>

## 小函数和 lambda 表达式

编写函数式风格程序时，你会经常需要很小的函数，作为谓词函数或者以某种方式来组合元素。

如果不存在你需要的函数，你就必须自己编写。一个编写小函数的方式是使用 `lambda` 表达式。`lambda` 接受一组参数以及组合这些参数的表达式，它会创建一个返回表达式值的匿名函数。

```text
adder = lambda x, y: x+y

print_assign = lambda name, value: name + '=' + str(value)
```

另一种替代方案就是通常的使用 `def` 语句来定义函数。

```text
def adder(x, y):
    return x + y

def print_assign(name, value):
    return name + '=' + str(value)
```

哪一种更受青睐呢？这是一个风格问题；我通常的做法是避免使用 `lambda`。
