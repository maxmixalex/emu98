# 4. Execution model

<a id="section-1"></a>

## 4.1. Code blocks

A Python program consists of code blocks. A block is a piece of program text executed as a unit. A module, a function body and a class definition are blocks. Each interactive command and each string passed to [`eval()`](python-11-builtins.en.md#api-eval) or [`exec()`](python-11-builtins.en.md#api-exec) is also a block.

A block executes in a frame. The frame holds local bindings and determines where and how execution continues when the block completes. Each function call, including a recursive call, creates a new frame.

A suite following [`if`](python-07-flow.en.md#section-1), [`for`](python-07-flow.en.md#section-2), `while` or [`try`](python-09-errors.en.md#section-2) executes in the surrounding block. The suite can bind names visible after it finishes. A loop that receives no items performs no assignment to its target. Any earlier binding therefore survives an empty loop.

```python
i = 12
for i in []:
    pass
print(i)  # 12
for i in [3, 7]:
    pass
print(i)  # 7
```

A comprehension or generator expression has its own iteration variables. Executing `a = [i*i for i in range(3)]` after `i = 12` gives `[0, 1, 4]` and leaves the surrounding `i` equal to 12. Using `for i in range(3):` to append items individually would leave the surrounding `i` equal to 2.

<a id="section-2"></a>

## 4.2. Binding of names

Names refer to objects. Parameters, assignment targets, imports, function definitions and class definitions introduce bindings. A binding operation anywhere in a function makes all references to that name local unless a [`global`](python-06-statements.en.md#section-8) or `nonlocal` declaration applies.

```python
x = 7
def read(flag):
    if flag:
        x = 12
    return x

print(read(True))  # 12
```

`read(False)` refers to the local variable `x` before it is bound. It raises [`NameError`](python-12-types-exceptions.en.md#api-NameError) with the message `local variable referenced before assignment`. The global binding of `x` is not considered.

<a id="section-3"></a>

## 4.3. Resolution of names

```text
global_stmt   ::= "global" identifier_list
nonlocal_stmt ::= "nonlocal" identifier_list
```

A scope defines the visibility of a name within a block. The nearest enclosing scope containing a binding resolves the name. The set of all scopes visible to a block is its environment.

Lookup of a free variable starts with the nearest enclosing function scope. A global name is sought first in the module namespace, then in the built-in namespace. [`global`](python-06-statements.en.md#section-8) refers to a module binding and `nonlocal` to an existing binding in the nearest enclosing function that defines the name. A class namespace does not enclose its methods in this sense.

A function can change a global list through a method without rebinding its name. An augmented assignment to the name counts as a binding even when the object supports in-place addition. Declare `global` before using the name in a function that assigns to it.

```python
history = []
calls = 0

def remember(x):
    global calls
    history.append(x)
    calls += 1

remember(3)
remember(5)
print(calls, history)  # 2 [3, 5]
```

`calls` belongs to the module where `remember` was defined. Importing that function into another module and defining a second `calls` there leaves the first binding unchanged. A `nonlocal` declaration must instead identify a binding in an enclosing function. A module-level variable does not satisfy that requirement.

The following program binds `step` in three namespaces. An unqualified `step` in the method refers to the global. `self.step` performs attribute lookup, using the class attribute when the instance has no such attribute.

```python
step = 1
class Scale:
    step = 2
    def settings(self):
        return step, self.step

a = Scale()
b = Scale()
a.step = 3
print(a.settings())  # (1, 3)
print(b.settings())  # (1, 2)
```

Executing `step = 4` at module scope changes the first result component in both calls to 4. Setting `Scale.step = 4` instead changes only the second component read by `b`. Instance `a` retains its own attribute.

<a id="section-4"></a>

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

Several functions created by one invocation can share a binding. Here both `read` and `add` refer to the enclosing parameter `total`. Only `add` assigns a new value to it, so only that function requires a [`nonlocal`](python-06-statements.en.md#section-8) declaration.

```python
def meter(total):
    def read():
        return total
    def add(value):
        nonlocal total
        total += value
    return read, add

read, add = meter(10)
add(4)
print(read())  # 14
```

When `meter` returns, the two inner functions retain the binding of `total` together. Assigning either `read` or `add` to another name does not create a separate count. A second call to `meter` produces a new pair of functions with an independent count.

<a id="section-5"></a>

## 4.5. Free variables

A nested function retains bindings for its free variables. A later assignment in the enclosing scope changes what the closure reads. A class namespace does not become an enclosing function scope for its methods. Use `self.name` to retrieve an instance attribute.

A loop inside a function can create several closures over a single variable. To retain a different value for each function, evaluate the value as a default argument when that function is defined.

```python
def build():
    late = []
    saved = []
    for k in range(3):
        late.append(lambda: k)
        saved.append(lambda n=k: n)
    return late, saved

a, b = build()
print([f() for f in a])  # [2, 2, 2]
print([f() for f in b])  # [0, 1, 2]
```

The first three functions read `k` when called, after the loop has finished. Each function in the second list has its own default for `n`. Passing an argument overrides that default. A mutable default would still be a reference to the original object.

<a id="section-6"></a>

## 4.6. Exceptions and stack unwinding

An exception interrupts normal control flow at the point where an error is detected. It can be handled in the current block or a block further up the call chain. The corresponding [`finally`](python-09-errors.en.md#section-5) clause runs when control leaves the protected suite.

Python uses a termination model of error handling. A handler can identify the problem and continue at an outer level. Retrying the failed operation requires explicitly re-entering the relevant code. See [Exceptions](python-09-errors.en.md).

A frame participates in handler selection while its invocation is active. A closure can read names retained from an enclosing function, yet exceptions still follow the current chain of calls. For example, a function may create and return another function within a [`try`](python-09-errors.en.md#section-2). When its caller later invokes the returned function, the creator's `try` is over and cannot catch a failure in that invocation.

<a id="section-7"></a>

## 4.7. Dynamic execution

A string passed to [exec](python-11-builtins.en.md#api-exec) forms a separate code block. Its assignments do not participate in deciding which names are local when compiling the enclosing function. Explicit namespace dictionaries let evaluations share selected bindings.

```python
base = {"scale": 2}
row = {"x": 7}
exec("y = scale * x", base, row)
print(row["y"])                  # 14
row["scale"] = 3
print(eval("scale*x", base, row))  # 21
print(base["scale"])             # 2
```

The first dynamic statement finds `x` in the local dictionary `row`, looks up `scale` in the global dictionary `base` and writes `y` to `row`. After the local binding of `scale` is added, the second lookup ends there. With a single dictionary, both lookups use the same namespace.

A [`global`](python-06-statements.en.md#section-8) declaration applies only to code compiled with that declaration. It cannot change the binding rules of a function enclosing a dynamic statement. See [Top-level components](python-toplevel.en.md) for the input forms accepted for files, interactive commands and expression evaluation.

Without an explicit namespace, [`eval`](python-11-builtins.en.md#api-eval) cannot access parameters of the calling function directly. Pass the required bindings in a dictionary.

```python
level = 3
def levels(level):
    return level, eval("level"), eval("level", {"level": level})

print(levels(8))  # (8, 3, 8)
```

The first expression uses the frame of `levels`, the second resolves the name from dynamic code using the module binding, and the third reads the supplied dictionary. The frame's parameter is likewise absent from [locals](python-11-builtins.en.md#api-locals).
