# 7. Modules

When you leave the interpreter and start it again, the functions and variables you defined are gone. Saving definitions in a file makes them available to scripts and interactive sessions. A longer program can be split across several files, with definitions imported where needed.

<a id="section-1"></a>

## 7.1. Creating a module

A module is a file containing Python definitions and statements. Its filename is the module name with the suffix `.py`. Save the [two functions from Chapter 5](python-functions.en.md#section-1) together in `fibo.py`.

```python
def fib(n):
    a, b = 0, 1
    while a < n:
        print(a, end=" ")
        a, b = b, a + b
    print()

def fib2(n):
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a + b
    return result
```

Press [[key:F4]] (SHELL) in the directory containing the file and import the module. The statement `import fibo` binds the module name `fibo` in the current namespace, giving access to its functions through that name.

```pycon
>>> import fibo
>>> fibo.fib(50)
0 1 1 2 3 5 8 13 21 34
>>> fibo.fib2(100)
[0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89]
>>> fibo.__name__
'fibo'
```

<a id="section-2"></a>

## 7.2. Importing names

Every module has its own namespace. Functions defined in it use that namespace as their global namespace. Two modules can use the same global name independently. Qualify an attribute with the module name to select it.

An import with `from` binds the specified names directly in the current namespace. This statement does not itself bind the name `fibo`.

```pycon
>>> from fibo import fib, fib2
>>> fib(30)
0 1 1 2 3 5 8 13 21
>>> fib2(5)
[0, 1, 1, 2, 3]
```

An `as` clause following a module name binds the imported module to the given alias. The `from` form can likewise give an alias to an imported object.

```pycon
>>> import fibo as numbers
>>> from fibo import fib2 as fibonacci
>>> numbers.fib2(20) == fibonacci(20)
True
```

The form `from fibo import *` may overwrite existing bindings by introducing many names at once. Listing the imported names also makes the origin of each function explicit.

<a id="section-3"></a>

## 7.3. Module initialization

A module can contain executable statements as well as function definitions. On the first import the interpreter executes top-level statements in file order to initialize the module. A function body runs only when the function is called.

For example, save these two lines in a separate file named `counter.py`.

```python
print("initializing")
count = 0
```

Repeated imports during one SHELL session normally retrieve the loaded module. Changes made to its attributes after the first import persist.

```pycon
>>> import counter
initializing
>>> counter.count += 1
>>> import counter
>>> counter.count
1
```

After editing a module, leave and reopen the SHELL to load its definitions again. When two modules import each other, definitions that have yet to execute are unavailable. Shared definitions can be moved to a third module imported by both.

<a id="section-4"></a>

## 7.4. Module and file names

Omit `.py` in an import statement and use a valid identifier. For example, `import fibo` imports `fibo.py`. A filename starting with a digit or containing a hyphen or space cannot be used directly in this form. Avoid naming files after built-in modules such as `math` and `random`.

Place this entry script in the same directory as `fibo.py`. Running it calls the functions supplied by the module. Running `fibo.py` alone only defines them.

```python
from fibo import fib2

terms = fib2(100)
print(len(terms))
print(sum(terms))
```

For the value of `__name__` when a file is run on the calculator, see [Program entry points](python-tportable.en.md#section-3).
