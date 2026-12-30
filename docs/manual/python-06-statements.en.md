# 7. Simple statements

A simple statement is contained within a single logical line. Several simple statements can occupy the same logical line, separated by semicolons.

```text
assignment ::= (targets "=")+ expression_list
augmented  ::= target augop expression
del_stmt   ::= "del" targets
assert_stmt ::= "assert" expression ["," expression]
return_stmt ::= "return" [expression_list]
```

<a id="section-1"></a>

## 7.1. Assignment targets

`target = expression`

Assignment binds names to values or modifies attributes and items of mutable objects. The expression list on the right is evaluated first. The resulting single object is then assigned to each target list from left to right.

Assignment is defined recursively by the form of the target. For an attribute or subscription, the corresponding object performs the assignment and decides whether it is valid. Assignments to earlier targets can affect the evaluation of later ones.

```python
items = [10, 20]
i = 0
i, items[i] = 1, items[0] + 3
print(items)  # [10, 13]
```

The right-hand side produces `(1, 13)`. The second target’s index is evaluated after `i` has been assigned, so the assignment changes `items[1]`. A mismatch in the number of items during unpacking raises [`ValueError`](python-12-types-exceptions.en.md#api-ValueError).

**Slice assignment**　A contiguous list slice can be replaced by a sequence of a different length. Assigning to an empty slice inserts items. Assigning an empty list deletes the selected region. The list retains its identity and all aliases see the new length.

```python
a = [10, 40]
b = a
a[1:1] = (20, 30)
print(b)  # [10, 20, 30, 40]
a[1:3] = []
print(b)  # [10, 40]
```

A contiguous slice accepts a list or tuple as the replacement sequence. Assigning a generator directly raises [`TypeError`](python-12-types-exceptions.en.md#api-TypeError). Convert it first with [`list`](python-11-builtins.en.md#api-list). Reading `a[::2]` is supported, but assigning to it or executing `del a[::2]` raises [`NotImplementedError`](python-12-types-exceptions.en.md#api-NotImplementedError).

<a id="section-2"></a>

## 7.2. Augmented assignment

Augmented assignment combines a binary operation and an assignment in one statement. It evaluates the target, evaluates the expression list on the right, performs the binary operation and assigns the result back to the original target. There is a single target, evaluated only once.

The effects of `x += y` and `x = x + y` may differ. The former operates in place when the object supports it. For example, it extends a list in place, whereas integer addition produces a new value.

```python
a = [1]
b = a
a += [2]
print(b, a is b)  # [1, 2] True
a = a + [3]
print(b, a is b)  # [1, 2] False
```

The first assignment extends the original list. The second addition creates a new list, then binds `a` to it. In `a[i] += f()`, locating the list slot and reading its value precede the call to `f`. An ordinary assignment `a[i] = f()` evaluates the call before locating the slot. This affects programs where `f` changes `a` or `i`.

Augmented assignment consists of a read, an operation and a store. The store is still attempted when the operation is performed in place. The first item of this tuple is a list. In-place addition to the list succeeds, but storing the result back in the immutable tuple fails.

```python
row = ([1],)
try:
    row[0] += [2]
except TypeError:
    print(row[0])  # [1, 2]
```

The [`TypeError`](python-12-types-exceptions.en.md#api-TypeError) leaves the appended item in place. Use `row[0].extend([2])` to extend the list directly. For a new tuple that leaves the old list intact use `new = (row[0] + [2],)`.

<a id="section-3"></a>

## 7.3. del

Deletion of a target list recursively deletes each target from left to right. Deleting a name removes its binding from the corresponding namespace. Attempting to delete an unbound name raises [`NameError`](python-12-types-exceptions.en.md#api-NameError). Other names can still refer to the same object.

Deletion of an attribute or subscription is delegated to its object. `del seq[i]` removes a list item and shifts subsequent elements left. `del mapping[key]` removes one entry, raising [`KeyError`](python-12-types-exceptions.en.md#api-KeyError) if the key is absent.

When deleting several known positions, process them from highest to lowest. Deleting a smaller index changes all larger indices. For example, deleting positions 1 and 3 in that order from a four-item list leaves the second index outside the shortened list.

```python
values = [4, 0, 8, 0]
for i in range(len(values) - 1, -1, -1):
    if values[i] == 0:
        del values[i]
print(values)  # [4, 8]
```

The statement `del a[:]` removes all items from a list. The statement `del a` removes the name binding. If `b` also refers to the list, the former empties `b` and the latter leaves all original items available through `b`. Within a function `del x` affects scope determination like an assignment to `x`. Deleting the module binding requires a `global x` declaration in that function.

<a id="section-4"></a>

## 7.4. pass

The `pass` statement is a null operation. It can serve as a placeholder where syntax requires a statement but no action is needed. Inside a loop, `pass` does not affect the remaining statements in the iteration.

```text
pass_stmt ::= "pass"
```

Indented comments and blank lines alone do not form a suite. A function with just `pass` as its body returns [`None`](python-12-constants.en.md#api-None) in the usual way. If calling the function should signal an error, explicitly raise [`NotImplementedError`](python-12-types-exceptions.en.md#api-NotImplementedError).

<a id="section-5"></a>

## 7.5. The assert statement

`assert test, message` evaluates the test first. A false result evaluates the message and raises [`AssertionError`](python-12-types-exceptions.en.md#api-AssertionError) with that value. The message is optional.

Use an assertion to state a condition the preceding computation is intended to establish. A rejected reading is part of ordinary input processing. Use a conditional or raise [`ValueError`](python-12-types-exceptions.en.md#api-ValueError) for that case. Write the diagnostic expression after the comma, so its cost is incurred only on failure. The form `assert (test, message)` tests a nonempty tuple and therefore succeeds even when `test` is false.

<a id="section-6"></a>

## 7.6. The return and yield statements

`return` terminates the call and passes its result to the caller. The default result is [`None`](python-12-constants.en.md#api-None). `yield` delivers a value to the caller of a generator and suspends the frame. See [Generators](python-08-functions.en.md).

```text
return_stmt ::= "return" [expression_list]
yield_stmt  ::= yield_expression
yield_expression ::= "yield" [expression_list | "from" expression]
```

`return` must occur in a function body. Any pending [`finally`](python-09-errors.en.md#section-5) clauses run after the return expression is evaluated and before the caller receives its value. `yield` can be used as an expression. `v = yield x` hands `x` to the caller first and binds `v` only upon resumption. Its value comes from [send](python-12-methods.en.md#api-generator.send).

The expression of a `return` is evaluated before leaving the function. If control passes through a `finally`, the pending return object is retained until cleanup finishes. Reassigning its former name in `finally` does not replace the selected object. Mutating the object there is visible to the caller. See [cleanup and control flow](python-09-errors.en.md#section-5).

<a id="section-7"></a>

## 7.7. The break and continue statements

`break` terminates the innermost enclosing loop. `continue` starts its next iteration. Neither can cross a function or class definition to control an outer loop. See [Compound statements](python-07-flow.en.md) for the loop `else` clause.

<a id="section-8"></a>

## 7.8. Other simple statements

```text
raise_stmt    ::= "raise" [expression ["from" expression]]
global_stmt   ::= "global" identifier ("," identifier)*
nonlocal_stmt ::= "nonlocal" identifier ("," identifier)*
```

[`raise`](python-09-errors.en.md#section-1) takes an exception class or instance. Omitting its argument while handling an exception raises the active exception again. See [Exceptions](python-09-errors.en.md) for propagation and handler matching.

A `global` or `nonlocal` declaration applies to the whole block. `global` directs references to the named module globals. `nonlocal` refers to existing bindings in enclosing function scopes. If several scopes bind the same name, the nearest binding is used. If none exists, compilation raises [`SyntaxError`](python-12-types-exceptions.en.md#api-SyntaxError). See [Name resolution](python-04-scope.en.md#section-3).

`import m as n` binds the module to `n`. `from m import v as n` binds the current value of `m.v` to `n`. Failure of a later import leaves earlier successful imports in effect. See [The import system](python-10-modules.en.md) for search and initialization.

<a id="section-9"></a>

## 7.9. Multiple assignment and unpacking

The statement `a = b = []` creates one list. The statement `a, b = [], []` creates two. Unpacking requires one value per target unless a starred target collects the remaining values into a list.

```python
first, *middle, last = [3, 4, 5, 6]
print(first, middle, last)  # 3 [4, 5] 6
i = 0
a = [10, 20]
i, a[i] = 1, 30
print(a)  # [10, 30]
```

The final assignment sets `i` to 1 before calculating the subscript of the target `a[i]`. Separate lines make the order explicit when the targets interact.

Unpacking accepts any iterable with the required number of elements. Nested targets are filled one level at a time. Assignment does not roll back targets already written when a later target fails.

```python
a = 0
row = [4]
try:
    a, row[1] = 3, 8
except IndexError:
    print(a, row)  # 3 [4]
```

Here unpacking succeeds. The write to `row[1]` fails because the list has no such position. To validate a record before modifying shared data, unpack into local names first and check all destination indices.

<a id="section-10"></a>

## 7.10. Expression statements

```text
expression_stmt ::= expression_list
```

An expression statement evaluates the expression list. In file input the result is discarded while effects of the evaluation remain. For example, `values.sort()` changes a list and `sorted(values)` creates a new one. As standalone expression statements only the first changes `values`.

The shell displays expression results other than [`None`](python-12-constants.en.md#api-None). `print("A")` writes the letter and returns `None`, so no additional result line appears. See [Interactive input](python-toplevel.en.md#section-3).
