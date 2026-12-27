# Scope and objects

## Lookup and assignment

Look up a name in the current function, enclosing functions, module, then built-ins. Assignment inside a function normally creates a local binding. Reading an uninitialized local is an error.

| Declaration | Binding changed |
| --- | --- |
| `global n` | n in this module |
| `nonlocal n` | Nearest existing n in an enclosing function |

## Closure lifetime

An inner function retains its captured variables after the outer call returns. Here a and b keep independent bindings of n.

```python
def counter(n):
    def step():
        nonlocal n
        n += 1
        return n
    return step

a = counter(4)
b = counter(9)
print(a(), b(), a())  # 5 10 6
```

## Classes and instances

`class Name(Base):` optionally names a base class. An instance method receives the instance as its first argument, conventionally self. The initializer `__init__` sets attributes on a new instance.

```python
class Point:
    def __init__(self, x):
        self.x = x

print(Point(3).x)  # 3
```

## Generators and yield

Calling a function containing yield creates an iterator. Each iteration runs to the next yield and retains local state. Returning or reaching the end finishes iteration.

```python
def down(n):
    while n > 0:
        yield n
        n -= 1

print(list(down(3)))  # [3, 2, 1]
```

[Contents](python.en.md)　[‹ Functions and calls](python-06-functions.en.md)　[Modules and dependencies ›](python-08-modules.en.md)
