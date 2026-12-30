# 10. Classes

A class groups data with the functions that operate on it. Defining a class creates a new type of object from which multiple instances can be made. Each instance can have its own attributes to maintain its state and use methods defined by the class to modify that state.

<a id="section-1"></a>

## 10.1. Class and instance objects

Executing a `class` statement creates a new namespace for the class body. When the body finishes, Python creates the class object and binds it to the class name. Class objects support attribute references and instantiation.

```python
class Complex:
    def __init__(self, realpart, imagpart):
        self.r = realpart
        self.i = imagpart

x = Complex(3.0, -4.5)
print(x.r, x.i)
```

Instantiation uses function call notation. The call `Complex(3.0, -4.5)` creates an instance. If the class defines an `__init__` method, instantiation automatically calls it. Here `self` receives the new instance and the other arguments are assigned to `realpart` and `imagpart`.

An instance's data attributes come into existence when assigned. Here `self.r` and `self.i` hold the real and imaginary parts. This example illustrates attribute initialization. Python's built-in `complex` type already implements complex arithmetic.

<a id="section-2"></a>

## 10.2. Method objects

A method binds a function to an object. Accessing an ordinary function of a class through an instance produces a method object. Calling it passes the instance as the first argument to the function. By convention the corresponding parameter is called `self`.

```python
class Counter:
    def __init__(self):
        self.value = 0

    def add(self, amount):
        self.value += amount
        return self.value

c = Counter()
print(c.add(3))
print(Counter.add(c, 4))
increment = c.add
print(increment(1))
```

The three calls print `3`, `7` and `8`. The expressions `c.add(3)` and `Counter.add(c, 3)` call the same function with the same arguments. A method object can be saved in a variable and called later. Here `increment` keeps references to both the instance `c` and the function `Counter.add`.

<a id="section-3"></a>

## 10.3. Class and instance variables

Instance variables normally hold data unique to each instance. Class variables hold attributes shared by instances. Here `kind` is a class variable while `name` and `tricks` are instance variables.

```python
class Dog:
    kind = "canine"

    def __init__(self, name):
        self.name = name
        self.tricks = []

    def add_trick(self, trick):
        self.tricks.append(trick)

d = Dog("Fido")
e = Dog("Buddy")
d.add_trick("roll over")
e.add_trick("play dead")
print(d.kind, d.name, d.tricks)
print(e.kind, e.name, e.tricks)
```

```text
canine Fido ['roll over']
canine Buddy ['play dead']
```

When `d.kind` is read, the instance has no attribute of that name, so the class provides it. Moving `tricks = []` into the class body and omitting its initialization in `__init__` would make every instance append to the same list. A similar issue arises with [mutable default values](python-functions.en.md#section-3).

<a id="section-4"></a>

## 10.4. Inheritance

A base class in parentheses after the class name defines an inheritance relationship. The derived class inherits attributes of the base class and can override its methods. These two classes compute one-way and return distances from the same list of segment lengths.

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

The built-in `isinstance` tests for an instance of a class or of a derived class, and `issubclass` tests the relationship between classes. Both `isinstance(ReturnTrip(road), Journey)` and `issubclass(ReturnTrip, Journey)` are true.

<a id="section-5"></a>

## 10.5. Special methods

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
