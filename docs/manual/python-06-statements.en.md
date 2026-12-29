# 6. Simple statements

[CASIO Python](python.en.md) » [Language reference](python-language.en.md) » 6. Simple statements  |  [Previous](python-05-expressions.en.md)  |  [Next](python-07-flow.en.md)

A simple statement fits on one logical line. Semicolons separate simple statements on the same line. An expression statement evaluates its expression. A script does not automatically display the value.

```text
assignment ::= (targets "=")+ expression_list
augmented  ::= target augop expression
del_stmt   ::= "del" targets
assert_stmt ::= "assert" expression ["," expression]
return_stmt ::= "return" [expression_list]
```

## 6.1. Assignment targets

`target = expression`

Evaluate the right side, then store into targets from left to right. A name binds an object. Attribute and subscript targets ask an existing object to change. The statement itself yields no expression value.

```python
items = [10, 20]
i = 0
i, items[i] = 1, items[0] + 3
print(items)  # [10, 13]
```

The two results are 1 and 13. The second target uses the new i, so the write goes to items[1]. An unpacking length mismatch raises ValueError.

## 6.2. Augmented assignment

`target += expression` locates the target once. A list can grow in place, making the change visible through aliases. Integer addition produces a new integer. `-=`, `*=` and `//=` use their respective operations.

## 6.3. del

`del name` unbinds a name. `del seq[i]` removes an item of a mutable sequence and shifts later items left. `del mapping[key]` deletes a pair or raises KeyError. Other names can still refer to the same object.

## 6.4. pass

`pass` does nothing. It fills a required suite. The rest of the iteration still runs after pass. Use `continue` to skip it.

## 6.5. The assert statement

`assert test, message` evaluates the test first. A false result evaluates the message and raises `AssertionError` with that value. The message is optional.

## 6.6. The return and yield statements

`return` terminates the call and passes its result to the caller. The default result is `None`. `yield` delivers a value to the caller of a generator and suspends the frame. See [Generators](python-08-functions.en.md).

## 6.7. The break and continue statements

`break` terminates the innermost enclosing loop. `continue` starts its next iteration. Neither can cross a function or class definition to control an outer loop. See [Compound statements](python-07-flow.en.md) for the loop `else` clause.

## 6.8. Other simple statements

See [Exceptions](python-09-errors.en.md) for `raise`, [The import system](python-10-modules.en.md) for `import` and `from` and [Execution model](python-04-scope.en.md) for the extent of `global` and `nonlocal` declarations.

## 6.9. Multiple assignment and unpacking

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
