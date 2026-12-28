# 6. Simple statements

```text
assignment ::= (targets "=")+ expression_list
augmented  ::= target augop expression
del_stmt   ::= "del" targets
assert_stmt ::= "assert" expression ["," expression]
return_stmt ::= "return" [expression_list]
```

## Assignment targets

`target = expression`

Evaluate the right side, then store into targets from left to right. A name binds an object. Attribute and subscript targets ask an existing object to change. The statement itself yields no expression value.

```python
items = [10, 20]
i = 0
i, items[i] = 1, items[0] + 3
print(items)  # [10, 13]
```

The two results are 1 and 13. The second target uses the new i, so the write goes to items[1]. An unpacking length mismatch raises ValueError.

## Augmented assignment

`target += expression` locates the target once. A list can grow in place, making the change visible through aliases. Integer addition produces a new integer. `-=`, `*=` and `//=` use their respective operations.

## del

`del name` unbinds a name. `del seq[i]` removes an item of a mutable sequence and shifts later items left. `del mapping[key]` deletes a pair or raises KeyError. Other names can still refer to the same object.

## pass

`pass` does nothing. It fills a required suite. The rest of the iteration still runs after pass. Use `continue` to skip it.

## Loop else

A for that exhausts its input or a while whose test becomes false runs its else suite. A break skips it. Normal completion includes zero iterations.

```python
for n in (4, 6, 9):
    if n % 2:
        print(n)
        break
else:
    print("none")
```

The search stops at 9 and prints only 9. An empty tuple prints none. See [control flow](python-07-flow.en.md).

## The assert statement

`assert test, message` evaluates the test first. A false result evaluates the message and raises `AssertionError` with that value. The message is optional.

[Table of contents](python.en.md)　[‹ Expressions](python-05-expressions.en.md)　[Compound statements ›](python-07-flow.en.md)
