# Glossary

<a id="section-1"></a>

## A - C

**argument**　A value passed to a function (or method) when calling the function. An argument can be passed by position or by keyword in the form `name=value`. See [Function definitions and calls](python-08-functions.en.md#section-2).

**attribute**　A value associated with an object which is usually referenced by name using dotted expressions. For example, if an object *o* has an attribute *a* it would be referenced as *o.a*.

**bytecode**　Python source code is compiled into bytecode, the internal representation of a Python program in the CPython interpreter.

**callable**　A callable is an object that can be called, possibly with a set of arguments, as in `f(x, y)`.

**class**　A template for creating user-defined objects. Class definitions normally contain method definitions which operate on instances of the class.

**class variable**　A variable defined in a class and intended to be modified only at class level (i.e., not in an instance of the class).

**closure variable**　A `free variable` referenced from a `nested scope` that is defined in an outer scope rather than being resolved at runtime from the globals or builtin namespaces.

**complex number**　An extension of the familiar real number system in which all numbers are expressed as a sum of a real part and an imaginary part.

**CPython**　The canonical implementation of the Python programming language, as distributed on python.org.

<a id="section-2"></a>

## D - F

**decorator**　A function returning another function, usually applied as a function transformation using the `@wrapper` syntax. See [Function definitions and calls](python-08-functions.en.md#section-7).

**dictionary**　An associative array, where arbitrary keys are mapped to values. The keys can be any object with `__hash__` and `__eq__` methods.

**dictionary comprehension**　A compact way to process all or part of the elements in an iterable and return a dictionary with the results.

**dictionary view**　The objects returned from [`dict.keys`](python-12-methods.en.md#api-dict.keys), [`dict.values`](python-12-methods.en.md#api-dict.values), and [`dict.items`](python-12-methods.en.md#api-dict.items) are called dictionary views.

**docstring**　A string literal which appears as the first expression in a class, function or module.

**duck-typing**　A programming style in which a method or attribute is simply called or used, without looking at the object’s type to determine if it has the right interface.

**exhausted**　An `iterator` that has produced all of its values is said to be `exhausted`.

**expression**　A piece of syntax which can be evaluated to some value.

**extension module**　A module written in C or C++, using Python's C API to interact with the core and with user code.

**file object**　An object exposing a file-oriented API (with methods such as `read` or `write`) to an underlying resource.

**floor division**　Mathematical division that rounds down to nearest integer.

**free variable**　A free variable is any variable used in a namespace which is not a local variable in that namespace. See [Execution model](python-04-scope.en.md).

**function**　A series of statements which returns some value to a caller. It can also be passed zero or more `arguments` which may be used in the execution of the body.

<a id="section-3"></a>

## G - I

**garbage collection**　The process of freeing memory when it is not used anymore.

**generator**　Informally used to mean either a `generator function` or a `generator iterator`, depending on context.

**generator expression**　An `expression` that returns an `iterator`.

**generator function**　A function which returns a generator iterator. It looks like a normal function except that it contains `yield` expressions for producing a series of values usable in a `for` loop or retrievable one at a time with [`next()`](python-11-builtins.en.md#api-next). See [Function definitions and calls](python-08-functions.en.md#section-6).

**generator iterator**　An iterator created by a generator function or a generator expression.

**hashable**　An object is *hashable* if it has a hash value which never changes during its lifetime (it needs a `__hash__` method), and can be compared to other objects (it needs an `__eq__` method).

**immutable**　An object with a fixed value. Immutable objects include numbers, strings and tuples.

**interactive**　Python has an interactive interpreter which means you can enter statements and expressions at the interpreter prompt, immediately execute them and see their results.

**interpreted**　Python is an interpreted language, as opposed to a compiled one, though the distinction can be blurry because of the presence of the bytecode compiler.

**iterable**　An object capable of returning its members one at a time.

**iterator**　An object representing a stream of data. Passing it repeatedly to the built-in function [`next()`](python-11-builtins.en.md#api-next) returns successive items in the stream. When no more data are available a [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration) exception is raised instead. See [Functional Programming HOWTO](python-functional.en.md#section-5).

<a id="section-4"></a>

## K - M

**key function**　A key function or collation function is a callable that returns a value used for sorting or ordering. See [Sorting techniques](python-sorting.en.md#section-2).

**lambda**　An anonymous inline function consisting of a single `expression` which is evaluated when the function is called. See [Function definitions and calls](python-08-functions.en.md#section-4).

**lexical analyzer**　Formal name for the *tokenizer*. See token.

**list**　A built-in Python `sequence`.

**list comprehension**　A compact way to process all or part of the elements in a sequence and return a list with the results.

**mapping**　A container object that supports key lookups. The built-in [`dict`](python-11-builtins.en.md#api-dict) type is a mapping.

**method**　A function which is defined inside a class body. If called as an attribute of an instance of that class, the method will get the instance object as its first `argument` (which is usually called `self`). See [Classes](python-tclasses.en.md).

**module**　An object that serves as an organizational unit of Python code. Modules have a namespace containing arbitrary Python objects.

**mutable**　An [`object`](python-11-builtins.en.md#api-object) with state that is allowed to change during the course of the program.

<a id="section-5"></a>

## N - R

**namespace**　The place where a variable is stored.

**nested scope**　The ability to refer to a variable in an enclosing definition.

**object**　Any data with state (attributes or value) and defined behavior (methods).

**parameter**　A named entity in a `function` (or method) definition that specifies an `argument` (or in some cases, arguments) that the function can accept.

**Pythonic**　An idea or piece of code which closely follows the most common idioms of the Python language, rather than implementing code using concepts common to other languages.

**REPL**　An acronym for the “read-eval-print loop”, another name for the interactive interpreter shell. On the calculator this is called SHELL. See [Using the Python Interpreter](python-interpreter.en.md).

<a id="section-6"></a>

## S - T

**sequence**　An `iterable` which supports efficient element access using integer indices via the `__getitem__` special method and defines a `__len__` method that returns the length of the sequence. Some built-in sequence types are [`list`](python-11-builtins.en.md#api-list), [`str`](python-11-builtins.en.md#api-str), [`tuple`](python-11-builtins.en.md#api-tuple), and [`bytes`](python-11-builtins.en.md#api-bytes).

**set comprehension**　A compact way to process all or part of the elements in an iterable and return a set with the results.

**slice**　An object of type [`slice`](python-11-builtins.en.md#api-slice), used to describe a portion of a `sequence`. A slice object is created when using the `slicing` form of `subscript notation`, with colons inside square brackets, such as in `variable_name[1:3:5]`.

**special method**　A method that is called implicitly by Python to execute a certain operation on a type, such as addition.

**standard library**　The collection of packages, modules and extension modules distributed as a part of the official Python interpreter package. See [The Python Standard Library](python-library.en.md).

**statement**　A statement is part of a suite (a "block" of code). A statement is either an `expression` or one of several constructs with a keyword, such as `if`, `while` or `for`.

**static type checker**　An external tool that reads Python code and analyzes it, looking for issues such as incorrect types. See [Type annotations](python-16-types.en.md).

**subscript**　The expression in square brackets in a subscription, for example `3` in `items[3]`.

**token**　A small unit of source code, generated by the `lexical analyzer` (also called the *tokenizer*). Names, numbers, strings, operators, newlines and similar are represented by tokens. See [Lexical analysis](python-02-lexical.en.md).

**triple-quoted string**　A string which is bound by three instances of either a quotation mark (") or an apostrophe (').

**type**　The type of a Python object determines what kind of object it is. Every object has a type.

**type hint**　An `annotation` that specifies the expected type for a variable, a class attribute, or a function parameter or return value. See [Type annotations](python-16-types.en.md).
