# Sorting techniques

The `list.sort()` method sorts a list in place. The `sorted()` function builds a new list from an iterable.

<a id="section-1"></a>

## Sorting basics

Call `sorted()` for a new list in ascending order.

```pycon
>>> sorted([5, 2, 3, 1, 4])
[1, 2, 3, 4, 5]
```

The `list.sort()` method modifies its list and returns `None`. It can save space when the original order is no longer needed.

```pycon
>>> a = [5, 2, 3, 1, 4]
>>> a.sort()
>>> a
[1, 2, 3, 4, 5]
```

Only lists have a `list.sort()` method. The function `sorted()` accepts any iterable, including a dictionary, which yields its keys.

```pycon
>>> sorted({1: 'D', 2: 'B', 3: 'B', 4: 'E', 5: 'A'})
[1, 2, 3, 4, 5]
```

<a id="section-2"></a>

## Key functions

The `key` argument of `list.sort()` and `sorted()` specifies a function of one argument. Its return value supplies the comparison key for an element. A common pattern is to select a field by index. This example orders students by age.

```pycon
>>> student_tuples = [
...     ('john', 'A', 15),
...     ('jane', 'B', 12),
...     ('dave', 'B', 10),
... ]
>>> sorted(student_tuples, key=lambda student: student[2])
[('dave', 'B', 10), ('jane', 'B', 12), ('john', 'A', 15)]
```

The same technique works with named attributes.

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

## Ascending and descending order

Set `reverse=True` to sort in descending order. Here the oldest student comes first.

```pycon
>>> sorted(student_tuples, key=lambda student: student[2], reverse=True)
[('john', 'A', 15), ('jane', 'B', 12), ('dave', 'B', 10)]
```

<a id="section-4"></a>

## Preserving the order of equal keys

Jane and Dave both have grade B. On the calculator, [`sorted`](python-11-builtins.en.md#api-sorted) may exchange elements with equal keys. Include the original position as a second key to keep Jane before Dave.

The decorate-sort-undecorate technique takes three steps. First, decorate each element with a key that determines its sort order. Next, sort the decorated list. Finally, discard the decoration to recover the elements in their new order. Here the first key is the student’s grade.

```pycon
>>> rows = [(student_objects[i].grade, i, student_objects[i])
...         for i in range(len(student_objects))]
>>> rows.sort()
>>> [student for grade, i, student in rows]
[('john', 'A', 15), ('jane', 'B', 12), ('dave', 'B', 10)]
```

Tuples compare lexicographically. If the first fields are equal, the next fields decide the order. Including the original index preserves the order of ties. The original objects need no comparison methods because two different records always have different indices.

Here is a complete program for a list of tuples. The output contains the original tuple objects.

```python
def by_grade(records):
    rows = [(records[i][1], i, records[i]) for i in range(len(records))]
    rows.sort()
    return [row[2] for row in rows]

students = [('john', 'A', 15), ('jane', 'B', 12), ('dave', 'B', 10)]
print(by_grade(students))
```
