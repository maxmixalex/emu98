# 7. Modules

When you quit the Python interpreter and enter it again, the definitions you made are lost. If you want to write a longer program, use a text editor to prepare input in a file and run that file as a script. As your program grows, you may want to split it into several files for easier maintenance. You may also want to use a useful function in several programs without copying its definition into each one.

Python provides a way to put definitions in a file and use them in a script or in an interactive session. Such a file is called a module. Definitions can be imported into other modules or into the main module.

<a id="section-1"></a>

## 7.1. Creating a Module

A module is a file containing Python definitions and statements. The file name is the module name with the suffix `.py`. Inside a module, the global variable `__name__` contains its name as a string. For instance, use the editor to create `fibo.py` in the current directory with the following contents.

```python
def fib(n):
    """Write Fibonacci series up to n."""
    a, b = 0, 1
    while a < n:
        print(a, end=' ')
        a, b = b, a+b
    print()

def fib2(n):
    """Return Fibonacci series up to n."""
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a+b
    return result
```

Now enter the interpreter and import the module.

```pycon
>>> import fibo
```

This adds just the module name `fibo` to the current namespace. Use this name to access the functions defined in the module.

```pycon
>>> fibo.fib(1000)
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377 610 987
>>> fibo.fib2(100)
[0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89]
>>> fibo.__name__
'fibo'
```

If you use a function often you can assign it to a local name.

```pycon
>>> fib = fibo.fib
>>> fib(500)
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377
```

<a id="section-2"></a>

## 7.2. More on Modules

Each module has its own private symbol table. All functions defined in the module use this table as their global symbol table. Consequently the author of a module can use global names without accidental clashes with names in a user’s program. To access the global variables of a module explicitly, use the same syntax as for its functions, `modname.itemname`.

Modules can import other modules. It is customary to put all [`import`](python-10-modules.en.md#section-1) statements at the beginning of a module or script. At the top level of a module, an imported module’s name is added to the global namespace.

A variant of `import` brings names from a module directly into the importing module’s namespace.

```pycon
>>> from fibo import fib, fib2
>>> fib(500)
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377
```

This statement by itself does not bind the name `fibo` in the current namespace.

Another variant imports all the names defined in a module.

```pycon
>>> from fibo import *
>>> fib(500)
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377
```

This imports all names that do not start with an underscore (`_`). In most cases it is best to avoid this form because it introduces an unknown set of names and may overwrite names you have already defined.

If a module name is followed by `as`, the name after `as` is bound directly to the imported module.

```pycon
>>> import fibo as fib
>>> fib.fib(500)
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377
```

This imports the same module as `import fibo`, under the name `fib`.

The same notation also works with `from`.

```pycon
>>> from fibo import fib as fibonacci
>>> fibonacci(500)
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377
```

<a id="section-3"></a>

## 7.3. Initialising Modules

A module can contain executable statements as well as function definitions. On the first import the interpreter executes top-level statements in file order to initialize the module.[^1] A function body runs only when the function is called.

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

## 7.4. Module and File Names

Omit `.py` in an import statement and use a valid identifier. For example, `import fibo` imports `fibo.py`. A filename starting with a digit or containing a hyphen or space cannot be used directly in this form. Avoid naming files after built-in modules such as `math` and `random`.

Place this entry script in the same directory as `fibo.py`. Running it calls the functions supplied by the module. Running `fibo.py` alone only defines them.

```python
from fibo import fib2

terms = fib2(100)
print(len(terms))
print(sum(terms))
```

For the value of `__name__` when a file is run on the calculator, see [Program entry points](python-tportable.en.md#section-3).

**Footnotes**

[^1]: A function definition is itself an executable statement. Executing a module-level definition adds the function name to the module’s global namespace.
