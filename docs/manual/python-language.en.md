# The Python Language Reference

This reference describes the syntax and core semantics of MicroPython. Formal notation is used for lexical and syntactic rules. Evaluation, name binding and exception handling are described in prose. For descriptions of built-ins and modules see [The Python Built-in Objects Reference](python-builtins.en.md) and [The Python Standard Library](python-library.en.md).

- [1. Introduction](python-01-files.en.md)

- [2. Lexical analysis](python-02-lexical.en.md)

- [3. Data model](python-03-collections.en.md)

- [4. Execution model](python-04-scope.en.md)

- [5. The import system](python-10-modules.en.md)

- [6. Expressions](python-05-expressions.en.md)

- [7. Simple statements](python-06-statements.en.md)

- [8. Compound statements](python-07-flow.en.md)

- [9. Top-level components](python-toplevel.en.md)

- [10. Grammar summary](python-grammar.en.md)

<a id="section-1"></a>

## Applying the rules to one statement

```python
a = [4, 7]
i = 1
a[i] += 3
print(a)  # [4, 10]
```

Lexical analysis recognizes `+=` as one token. The grammar admits `a[i]` as the single target of an augmented assignment. Evaluation first resolves `a` and `i`, then reads the selected element. Integer addition produces 10. Assignment writes that value into the same slot. Other references to the list see the update.

The same syntax can fail at different points. An unbound `i` prevents subscription, an index of 2 exceeds the list bounds and a tuple in place of the list rejects the final write. These conditions are determined by execution and cannot be inferred from the token sequence alone.

The same line involves scope as well. Put the first three statements in a function and both `a = [4, 7]` and `i = 1` establish local names. Put only `a[i] += 3` in the function and the target is a position in a list, so the function can still look up `a` and `i` in the module. With `a += [3]` the target becomes the name itself. The function needs a local binding for `a` or a declaration that it is global.

The relevant rules appear in several places. [Augmented assignment](python-06-statements.en.md#section-2) specifies the target, the order of evaluation and the final store. [Name resolution](python-04-scope.en.md#section-3) determines where a name obtains its object. [Instances and special methods](python-03-collections.en.md#section-4) explains why a different type of object can change the meaning of subscription and addition.
