# Language reference

This reference specifies the syntax and meaning of program constructs. Lexical analysis divides source into logical lines and tokens. The expression and statement rules determine the operations. The execution model describes name resolution, calls and exception handling.

The chapters below define the terms used in the grammar. For methods, arguments and return values of particular objects, see the [library reference](python-library.en.md). For differences between interpreters, see [versions and compatibility](python-versions.en.md).

- [1. Introduction](python-01-files.en.md)
  - [1.1. Notation](python-01-files.en.md#section-1)
  - [1.2. File conventions](python-01-files.en.md#section-2)
  - [1.3. Interpreter profiles](python-01-files.en.md#section-3)
  - [1.4. From source to execution](python-01-files.en.md#section-4)

- [2. Lexical analysis](python-02-lexical.en.md)
  - [2.1. Line structure](python-02-lexical.en.md#section-1)
  - [2.2. Identifiers and keywords](python-02-lexical.en.md#section-2)
  - [2.3. String and bytes literals](python-02-lexical.en.md#section-3)
  - [2.4. Numeric literals](python-02-lexical.en.md#section-4)
  - [2.5. Operators and delimiters](python-02-lexical.en.md#section-5)

- [3. Data model](python-03-collections.en.md)
  - [3.1. Objects, values and types](python-03-collections.en.md#section-1)
  - [3.2. The standard type hierarchy](python-03-collections.en.md#section-2)
  - [3.3. Containers and references](python-03-collections.en.md#section-3)
  - [3.4. Instances and special methods](python-03-collections.en.md#section-4)
  - [3.5. Hashable objects](python-03-collections.en.md#section-5)
  - [3.6. Iteration protocol](python-03-collections.en.md#section-6)
  - [3.7. Object lifetime](python-03-collections.en.md#section-7)
  - [3.8. User-defined iterators](python-03-collections.en.md#section-8)
  - [3.9. Operand order in numeric operations](python-03-collections.en.md#section-9)

- [4. Execution model](python-04-scope.en.md)
  - [4.1. Code blocks](python-04-scope.en.md#section-1)
  - [4.2. Binding of names](python-04-scope.en.md#section-2)
  - [4.3. Resolution of names](python-04-scope.en.md#section-3)
  - [4.4. Closure lifetime](python-04-scope.en.md#section-4)
  - [4.5. Free variables](python-04-scope.en.md#section-5)
  - [4.6. Exceptions and stack unwinding](python-04-scope.en.md#section-6)
  - [4.7. Dynamic execution](python-04-scope.en.md#section-7)

- [5. The import system](python-10-modules.en.md)
  - [5.1. import and from](python-10-modules.en.md#section-1)
  - [5.2. Module initialization](python-10-modules.en.md#section-2)
  - [5.3. Two-file project](python-10-modules.en.md#section-3)
  - [5.4. How F5 collects dependencies](python-10-modules.en.md#section-4)
  - [5.5. Diagnosing import problems](python-10-modules.en.md#section-5)

- [6. Expressions](python-05-expressions.en.md)
  - [6.1. Atoms and displays](python-05-expressions.en.md#section-1)
  - [6.2. Primaries](python-05-expressions.en.md#section-2)
  - [6.3. Arithmetic and shifts](python-05-expressions.en.md#section-3)
  - [6.4. Comparisons and Boolean operations](python-05-expressions.en.md#section-4)
  - [6.5. Operators from high to low precedence](python-05-expressions.en.md#section-5)
  - [6.6. Evaluation order](python-05-expressions.en.md#section-6)
  - [6.7. Comprehensions and generator expressions](python-05-expressions.en.md#section-7)
  - [6.8. Bitwise operations](python-05-expressions.en.md#section-8)
  - [6.9. Expression lists](python-05-expressions.en.md#section-9)

- [7. Simple statements](python-06-statements.en.md)
  - [7.1. Assignment targets](python-06-statements.en.md#section-1)
  - [7.2. Augmented assignment](python-06-statements.en.md#section-2)
  - [7.3. del](python-06-statements.en.md#section-3)
  - [7.4. pass](python-06-statements.en.md#section-4)
  - [7.5. The assert statement](python-06-statements.en.md#section-5)
  - [7.6. The return and yield statements](python-06-statements.en.md#section-6)
  - [7.7. The break and continue statements](python-06-statements.en.md#section-7)
  - [7.8. Other simple statements](python-06-statements.en.md#section-8)
  - [7.9. Multiple assignment and unpacking](python-06-statements.en.md#section-9)
  - [7.10. Expression statements](python-06-statements.en.md#section-10)

- [8. Compound statements](python-07-flow.en.md)
  - [8.1. if, elif and else](python-07-flow.en.md#section-1)
  - [8.2. Iteration and early exits](python-07-flow.en.md#section-2)
  - [8.3. The else clause of a loop](python-07-flow.en.md#section-3)
  - [8.4. The with statement](python-07-flow.en.md#section-4)
  - [8.5. Class definitions](python-07-flow.en.md#section-5)
  - [8.6. Classes and instances](python-07-flow.en.md#section-6)

- [8.7. Function definitions and calls](python-08-functions.en.md)
  - [8.7.1. def](python-08-functions.en.md#section-1)
  - [8.7.2. Calls and argument binding](python-08-functions.en.md#section-2)
  - [8.7.3. return](python-08-functions.en.md#section-3)
  - [8.7.4. lambda](python-08-functions.en.md#section-4)
  - [8.7.5. Default values and variable argument lists](python-08-functions.en.md#section-5)
  - [8.7.6. Generator functions](python-08-functions.en.md#section-6)
  - [8.7.7. Decorators](python-08-functions.en.md#section-7)

- [8.8. Exceptions](python-09-errors.en.md)
  - [8.8.1. Raising exceptions](python-09-errors.en.md#section-1)
  - [8.8.2. try statement](python-09-errors.en.md#section-2)
  - [8.8.3. Propagation](python-09-errors.en.md#section-3)
  - [8.8.4. Selecting a handler](python-09-errors.en.md#section-4)
  - [8.8.5. Cleanup and control flow](python-09-errors.en.md#section-5)
  - [8.8.6. Reading an exception report](python-09-errors.en.md#section-6)

- [9. Top-level components](python-toplevel.en.md)
  - [9.1. Complete programs](python-toplevel.en.md#section-1)
  - [9.2. File input](python-toplevel.en.md#section-2)
  - [9.3. Interactive input](python-toplevel.en.md#section-3)
  - [9.4. Expression input](python-toplevel.en.md#section-4)

- [10. Grammar summary](python-grammar.en.md)
  - [10.1. Files and suites](python-grammar.en.md#section-1)
  - [10.2. Simple statements](python-grammar.en.md#section-2)
  - [10.3. Import and binding](python-grammar.en.md#section-3)
  - [10.4. Compound statements](python-grammar.en.md#section-4)
  - [10.5. Expressions](python-grammar.en.md#section-5)
  - [10.6. Reading a derivation](python-grammar.en.md#section-6)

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
