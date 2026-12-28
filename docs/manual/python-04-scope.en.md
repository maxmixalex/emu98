# 4. Execution model

[CASIO Python](python.en.md) » 4. Execution model　|　[previous](python-03-collections.en.md)　|　[next](python-05-expressions.en.md)

## 4.1. Code blocks

A module, a function body and a class body each form a code block. A block runs in an execution frame. Every call creates a frame, including a recursive call. The frame holds local bindings and enough information to resume the caller.

## 4.2. Binding of names

Parameters, assignment targets, imports, function definitions and class definitions bind names. A binding anywhere in a function makes the name local throughout the body unless a `global` or `nonlocal` declaration applies. Whether a branch executes during a particular call is immaterial.

```python
x = 7
def read(flag):
    if flag:
        x = 12
    return x

print(read(True))  # 12
```

A call to `read(False)` would read an unbound local. The module binding of `x` to 7 is not consulted.

## 4.3. Resolution of names

```text
global_stmt   ::= "global" identifier_list
nonlocal_stmt ::= "nonlocal" identifier_list
```

A free variable is sought in the nearest enclosing function scope first. Global lookup searches the module and then the built-in namespace. `global` designates a module binding. `nonlocal` selects an existing binding in the nearest enclosing function that defines the name. Class attributes do not form an enclosing scope for methods.

## 4.4. Closure lifetime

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

## 4.5. Free variables

A nested function retains bindings for its free variables. A later assignment in the enclosing scope changes what the closure reads. A class namespace does not become an enclosing function scope for its methods. Use `self.name` to retrieve an instance attribute.

## 4.6. Exceptions and stack unwinding

When an exception occurs, the interpreter searches the current frame for a matching handler. An unhandled exception propagates to the caller. Each applicable `finally` clause runs on the way out. See [Exceptions](python-09-errors.en.md).

[CASIO Python](python.en.md) » 4. Execution model　|　[previous](python-03-collections.en.md)　|　[next](python-05-expressions.en.md)
