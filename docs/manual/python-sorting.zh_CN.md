# 排序技巧

内置列表方法 [`list.sort()`](python-12-methods.zh_CN.md#api-list.sort) 原地修改列表，而内置函数 [`sorted()`](python-11-builtins.zh_CN.md#api-sorted) 由可迭代对象新建有序列表。

<a id="section-1"></a>

## 排序的基础知识

普通的升序排序非常容易：只需调用 [`sorted()`](python-11-builtins.zh_CN.md#api-sorted) 函数。它返回新有序列表：

```pycon
>>> sorted([5, 2, 3, 1, 4])
[1, 2, 3, 4, 5]
```

亦可用 `list.sort()` 方法。它原地修改原列表（并返回 `None` 以避免混淆）。往往不如 `sorted()` 方便，但若不需原列表，用它会略高效些。

```pycon
>>> a = [5, 2, 3, 1, 4]
>>> a.sort()
>>> a
[1, 2, 3, 4, 5]
```

另一个区别是 [`list.sort()`](python-12-methods.zh_CN.md#api-list.sort) 方法只为列表定义，而 [`sorted()`](python-11-builtins.zh_CN.md#api-sorted) 函数接受任何可迭代对象。

```pycon
>>> sorted({1: 'D', 2: 'B', 3: 'B', 4: 'E', 5: 'A'})
[1, 2, 3, 4, 5]
```

<a id="section-2"></a>

## 键函数

`list.sort()` 方法和 `sorted()` 函数都有一个 `key` 形参，用以指定在比较之前对每个列表元素调用的函数。`key` 形参的值需为一元函数（或其它可调用对象），其返回值用于排序。

常见的模式是用对象的某一些索引作为键对复杂对象排序。例如：

```pycon
>>> student_tuples = [
...     ('john', 'A', 15),
...     ('jane', 'B', 12),
...     ('dave', 'B', 10),
... ]
>>> sorted(student_tuples, key=lambda student: student[2])
[('dave', 'B', 10), ('jane', 'B', 12), ('john', 'A', 15)]
```

同样的方法对于有具名属性的对象也适用。例如：

```pycon
>>> class Student:
...     def __init__(self, name, grade, age):
...         self.name = name
...         self.grade = grade
...         self.age = age
...     def __repr__(self):
...         return repr((self.name, self.grade, self.age))

>>> student_objects = [
...     Student('john', 'A', 15),
...     Student('jane', 'B', 12),
...     Student('dave', 'B', 10),
... ]
>>> sorted(student_objects, key=lambda student: student.age)
[('dave', 'B', 10), ('jane', 'B', 12), ('john', 'A', 15)]
```

<a id="section-3"></a>

## 升序与降序

[`list.sort()`](python-12-methods.zh_CN.md#api-list.sort) 和 [`sorted()`](python-11-builtins.zh_CN.md#api-sorted) 接受布尔形参 *reverse* 用于标记降序排序。例如，将学生数据按 *age* 倒序排序：

```pycon
>>> sorted(student_tuples, key=lambda student: student[2], reverse=True)
[('john', 'A', 15), ('jane', 'B', 12), ('dave', 'B', 10)]
```

<a id="section-4"></a>

## 排序键相同时保留原有顺序

按成绩排列学生时，Jane 和 Dave 的成绩同为 B。如果要求 Jane 仍排在 Dave 之前，可以把原下标作为第二个排序键。计算器上的 [`sorted`](python-11-builtins.zh_CN.md#api-sorted) 不保证键相等的两项维持原有顺序。

装饰 - 排序 - 去装饰 (Decorate-Sort-Undecorate) 得名于它的三个步骤：

首先，用控制排序顺序的新值装饰初始列表。

其次，排序装饰后的列表。

最后，去除装饰即得按新顺序排列的初始值的列表。

例如，用 DSU 方法按 *grade* 排序学生数据：

```pycon
>>> rows = [(student_objects[i].grade, i, student_objects[i])
...         for i in range(len(student_objects))]
>>> rows.sort()
>>> [student for grade, i, student in rows]
[('john', 'A', 15), ('jane', 'B', 12), ('dave', 'B', 10)]
```

这个方法之所以有效是因为元组按字典顺序进行比较，先比较第一项。如果它们相同则比较第二个项目，依此类推。

不一定在所有情况下都要在装饰列表中包含索引 *i* ，但包含它有两个好处：

排序是稳定的，如果两个项具有相同的键，它们的顺序将保留在排序列表中。

原始项目不必具有可比性，因为装饰元组的排序最多由前两项决定。因此，例如原始列表可能包含无法直接排序的复数。

按成绩排列元组的完整程序如下。返回值中的元组与输入列表中的元组是同一批对象。

```python
def by_grade(records):
    rows = [(records[i][1], i, records[i]) for i in range(len(records))]
    rows.sort()
    return [row[2] for row in rows]

students = [('john', 'A', 15), ('jane', 'B', 12), ('dave', 'B', 10)]
print(by_grade(students))
```
