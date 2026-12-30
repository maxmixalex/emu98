# 10. Classes

So far we have often kept data in a list and passed that list to functions. Sometimes a few pieces of data always go together and only certain operations on them make sense. A trip meter remembers a starting reading as well as the current reading, and needs a fresh starting point for each trip. A class is a convenient way to keep such data and operations together.

<a id="section-1"></a>

## 10.1. Classes and instances

A `class` statement creates a new type. Here `Trip` describes a meter that records distances in kilometres. Calling `Trip(120)` produces an object of that type, called an instance.

```python
class Trip:
    def __init__(self, reading):
        self.start = reading
        self.current = reading

    def add(self, km):
        self.current += km

    def distance(self):
        return self.current - self.start

a = Trip(120)
b = Trip(900)
a.add(7)
a.add(5)
b.add(3)
print(a.distance(), b.distance())
```

The method `__init__` has a special purpose. When an instance is created the interpreter passes the instance and the arguments from the call to this method. In `a = Trip(120)`, `reading` is 120 and `self` is the object about to become known as `a`. Assigning to `self.start` creates an attribute called `start` on that object.

The two calls create distinct instances. Both provide an `add` method but each has its own `current`. After two additions the current reading of `a` is 132. With a single addition the reading of `b` is 903. The final line prints the distances covered on the two trips, 12 and 3.

<a id="section-2"></a>

## 10.2. How a method gets its instance

The function `Trip.add` is defined in the class. Looking it up through the instance as `a.add` combines that function with the instance to make a bound method. Calling `a.add(7)` has the same effect as writing `Trip.add(a, 7)` explicitly. This explains why there are two parameters in the definition but only one number in the call. The conventional name for the first parameter is `self`.

A method can itself be saved in a variable. Here we save a method of a list. The call to `put` inside the loop always appends to the same list even though the name of that list no longer appears in the call. You can use a method of your own class in just the same way.

```python
distances = []
put = distances.append
for d in [7, 5, 3]:
    put(d)
print(distances)
```

<a id="section-3"></a>

## 10.3. Class and instance variables

If every meter uses kilometres we can write `unit = "km"` once in the class body. The places visited on a trip, on the other hand, vary from trip to trip. By creating the list inside `__init__` we supply a separate list for each instance.

```python
class Route:
    unit = "km"

    def __init__(self, origin):
        self.stops = [origin]

local = Route("Pier")
express = Route("Pier")
local.stops.append("Market")
print(local.unit, local.stops)
print(express.unit, express.stops)
```

When `local.unit` is read, the instance has no attribute of that name and the lookup finds it in the class. Placing `stops = []` in the class body and merely calling `self.stops.append(origin)` would cause both routes to add stops to one list. The class body runs once when the class is created, much like the expression for a [mutable default](python-08-functions.en.md#section-5).

<a id="section-4"></a>

## 10.4. Inheritance

On some routes the traveller returns by the same road, covering twice the outward distance. Define a class for a one-way journey and derive a second one from it for the return journey. Only the method that differs needs to be written again.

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

The class `ReturnTrip` inherits the initialisation method from `Journey` and supplies its own `distance`. The one expression `trip.distance()` therefore gives 15 and then 30. Inside the derived method, `super().distance()` continues the lookup in the base class. Writing `self.distance()` would call the very same method again and again.

<a id="section-5"></a>

## 10.5. Supporting familiar operations

By defining `__len__` and `__getitem__` a class can support `len(obj)` and `obj[i]`. A meter could keep just the cumulative readings and subtract them only when asked for a particular leg.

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

The list supplied to `Legs` must include at least a starting reading. Our four readings describe three legs, the middle one of length 5. This class accepts only nonnegative integer indices. Negative indices and slices would need rules of their own. See the [data model](python-03-collections.en.md) for more on special methods.
