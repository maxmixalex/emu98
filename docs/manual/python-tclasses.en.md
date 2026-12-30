# 10. Classes

Classes provide a means of bundling data and functionality together. Creating a new class creates a new type of object and allows new instances of that type to be made. Each instance can have attributes attached to maintain its state, and methods defined by the class for modifying that state.

<a id="section-1"></a>

## 10.1. Names and Objects

Objects have individual identities, and several names, even in different scopes, can be bound to the same object. This is known as aliasing. It usually matters most with mutable objects such as lists and dictionaries. A function receiving such an object can modify it, and the caller sees the change.

<a id="section-2"></a>

## 10.2. Python Scopes and Namespaces

Before introducing classes, we need to look at Python’s scope rules. Class definitions make use of namespaces, and it is useful to know how scopes work in other contexts as well.

A namespace is a mapping from names to objects. Examples include the set of built-in names, the global names in a module and the local names of a function invocation. Two modules can both define a function named `maximize` without confusion. Prefix each function with the appropriate module name.

A name following a dot is an attribute. For instance, in the expression `z.real`, `real` is an attribute of `z`. A reference to a name in a module is also an attribute reference.

Attributes may be read-only or writable. Writable attributes can be assigned to, and deleted with [`del`](python-06-statements.en.md#section-3).

A function’s local namespace is created when the function is called and forgotten when the function returns or raises an exception that it does not handle. Each recursive invocation has its own local namespace.

A scope is a textual region of a Python program where a namespace is directly accessible. Direct access means that an unqualified reference looks for the name in that namespace.

Although scopes are determined statically, they are used dynamically. At any time the interpreter can search these nested scopes in order.

- The innermost scope, containing local names.
- Scopes of enclosing functions, searched from the nearest outwards.
- The global names of the current module.
- The namespace containing built-in names.

A name declared global refers to a name in the module’s global scope. To rebind a variable found in an enclosing function, use [`nonlocal`](python-06-statements.en.md#section-8). Without this declaration, an assignment would create a new local variable and leave the outer variable unchanged.

The `global` statement indicates that names are to be bound in the global scope. The `nonlocal` statement indicates that names are to be bound in an enclosing function scope.

<a id="section-3"></a>

## 10.3. Scopes and Namespaces Example

This example illustrates the effects of assignments in different scopes, including [`global`](python-06-statements.en.md#section-8) and `nonlocal`.

```python
def scope_test():
    def do_local():
        spam = "local spam"

    def do_nonlocal():
        nonlocal spam
        spam = "nonlocal spam"

    def do_global():
        global spam
        spam = "global spam"

    spam = "test spam"
    do_local()
    print("After local assignment:", spam)
    do_nonlocal()
    print("After nonlocal assignment:", spam)
    do_global()
    print("After global assignment:", spam)

scope_test()
print("In global scope:", spam)
```

The output is

```text
After local assignment: test spam
After nonlocal assignment: nonlocal spam
After global assignment: nonlocal spam
In global scope: global spam
```

The local assignment, which is the default, leaves the binding of `spam` in `scope_test` unchanged. The `nonlocal` assignment changes it. The `global` assignment changes the module-level binding.

There was no previous binding of `spam` at module level before the `global` assignment.

<a id="section-4"></a>

## 10.4. Class Definition Syntax

The simplest form of a class definition looks like this.

```python
class ClassName:
    pass
```

Like a function definition, a class definition must be executed before it has any effect. It can be placed in a branch of an [`if`](python-07-flow.en.md#section-1) statement or inside a function.

Entering a class definition creates a new namespace and uses it as the local scope. Local assignments, in particular function definitions, bind names in this namespace.

When the end of the class definition is reached, a class object is created from that namespace. The previous scope is restored and the class object is bound there to the name given in the class header, here `ClassName`.

<a id="section-5"></a>

## 10.5. Class Objects

Class objects support two operations, attribute references and instantiation.

Attribute references use the standard syntax `obj.name`. Valid names include those that were present in the class namespace when the class was created. For example,

```python
class MyClass:
    """A simple example class"""
    i = 12345

    def f(self):
        return 'hello world'
```

Both `MyClass.i` and `MyClass.f` are valid attribute references, returning an integer and a function object respectively. Class attributes can also be assigned, so you can change `MyClass.i`.

Instantiation uses function notation. Think of the class object as a parameterless function that returns a new instance of the class.

```text
x = MyClass()
```

This creates a new instance and assigns it to the local variable `x`.

Instantiating a class creates an empty object. Many classes require instances customised to a specific initial state. A class can therefore define a special method named `__init__()`.

```text
def __init__(self):
    self.data = []
```

When present, `__init__()` is called automatically on the newly created instance. This creates an initialised instance.

```text
x = MyClass()
```

Arguments given when instantiating a class are passed to `__init__()`.

```python
class Complex:
    def __init__(self, realpart, imagpart):
        self.r = realpart
        self.i = imagpart
x = Complex(3.0, -4.5)
print((x.r, x.i))
```

```text
(3.0, -4.5)
```

<a id="section-6"></a>

## 10.6. Instance Objects

Instances have two kinds of attributes, data attributes and methods.

Data attributes need no declaration. Like local variables, they spring into existence when first assigned. If `x` is an instance of `MyClass`, this example prints `16` and leaves no trace.

```text
x.counter = 1
while x.counter < 10:
    x.counter = x.counter * 2
print(x.counter)
del x.counter
```

A method is a function that belongs to an object.

A function attribute of a class defines a corresponding method of its instances. The attribute `x.f` is a valid method reference because `MyClass.f` is a function. The integer `MyClass.i` does not define a method. The value of `x.f` is a method object.

<a id="section-7"></a>

## 10.7. Method Objects

A method is often called immediately after it is bound.

```pycon
>>> x = MyClass()
>>> x.f()
'hello world'
>>> xf = x.f
>>> xf()
'hello world'
```

Although the definition of `f()` specifies an argument, we called `x.f()` without one. What happened to the argument? A function would normally raise an exception if called without a required argument, even if it never used the value.

The instance is passed as the first argument of the function. In our example, `x.f()` is equivalent to `MyClass.f(x)`. In general, calling a method with n arguments is equivalent to calling the underlying function with the instance inserted before those n arguments.

When an attribute lookup finds a function in the class, references to the function and the instance are packaged into a method object. A call to that method constructs a new argument list containing the instance followed by the supplied arguments, then calls the function.

<a id="section-8"></a>

## 10.8. Class and Instance Variables

Instance variables hold data unique to each instance. Class variables hold data shared by all instances.

```python
class Dog:
    kind = 'canine'

    def __init__(self, name):
        self.name = name
```

```pycon
>>> d = Dog('Fido')
>>> e = Dog('Buddy')
>>> d.kind
'canine'
>>> e.kind
'canine'
>>> d.name
'Fido'
>>> e.name
'Buddy'
```

Sharing mutable objects such as lists and dictionaries can have surprising effects. A list named `tricks` should not be a class variable in this example, since all dogs would share the same list.

```python
class Dog:
    tricks = []

    def __init__(self, name):
        self.name = name

    def add_trick(self, trick):
        self.tricks.append(trick)
```

```pycon
>>> d = Dog('Fido')
>>> e = Dog('Buddy')
>>> d.add_trick('roll over')
>>> e.add_trick('play dead')
>>> d.tricks
['roll over', 'play dead']
```

The correct design uses an instance variable instead.

```python
class Dog:
    def __init__(self, name):
        self.name = name
        self.tricks = []

    def add_trick(self, trick):
        self.tricks.append(trick)
```

```pycon
>>> d = Dog('Fido')
>>> e = Dog('Buddy')
>>> d.add_trick('roll over')
>>> e.add_trick('play dead')
>>> d.tricks
['roll over']
>>> e.tricks
['play dead']
```

If the same attribute name occurs on an instance and in a class, lookup gives priority to the instance.

```python
class Warehouse:
   purpose = 'storage'
   region = 'west'
w1 = Warehouse()
print(w1.purpose, w1.region)
w2 = Warehouse()
w2.region = 'east'
print(w2.purpose, w2.region)
```

```text
storage west
storage east
```

<a id="section-9"></a>

## 10.9. Inheritance

A derived class definition has the following form.

```text
class DerivedClassName(BaseClassName):
    pass
```

A derived class definition executes like a base class definition. The base class is remembered when constructing the new class object. If a requested attribute cannot be found in the class, the search proceeds to its base class. The rule applies recursively.

Instantiating a derived class requires no special notation. `DerivedClassName()` creates an instance. Looking up a method searches the class and its base classes for a function.

Derived classes can override methods. A method of a base class calling another method on the same instance may end up calling an override defined in the derived class.

```python
class Journey:
    def __init__(self, lengths):
        self.lengths = lengths

    def distance(self):
        return sum(self.lengths)

class ReturnTrip(Journey):
    def distance(self):
        return 2 * super().distance()

road = [7, 5, 3]
for trip in [Journey(road), ReturnTrip(road)]:
    print(trip.distance())
```

The `ReturnTrip` class inherits initialization from `Journey` and overrides `distance`. Inside the loop, `trip.distance()` returns `15` and `30` according to the type of the instance. The expression `super().distance()` continues the search in the base class. A call to `self.distance()` here would call the current method recursively.

The built-in [`isinstance`](python-11-builtins.en.md#api-isinstance) tests for an instance of a class or of a derived class, and [`issubclass`](python-11-builtins.en.md#api-issubclass) tests the relationship between classes. Both `isinstance(ReturnTrip(road), Journey)` and `issubclass(ReturnTrip, Journey)` are true.

<a id="section-10"></a>

## 10.10. Special Methods

Special methods let user-defined classes participate in existing operations. For example, `__len__` and `__getitem__` implement `len(obj)` and `obj[i]` respectively. This class stores cumulative readings and computes the difference between adjacent readings when a segment length is requested.

```python
class Legs:
    def __init__(self, readings):
        self.readings = readings

    def __len__(self):
        return len(self.readings) - 1

    def __getitem__(self, i):
        if i < 0 or i >= len(self):
            raise IndexError(i)
        return self.readings[i + 1] - self.readings[i]

route = Legs([120, 127, 132, 135])
print(len(route), route[1])
```

The `Legs` class requires at least one initial reading. Four readings define three segments. The middle segment, `route[1]`, has length `5`. This class accepts only nonnegative integer indices. Negative indices and slices require additional handling. See the [Data model](python-03-collections.en.md) for special methods.
