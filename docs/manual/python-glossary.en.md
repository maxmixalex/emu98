# Glossary

[CASIO Python](python.en.md) » Glossary  |  [Previous](python-index.en.md)  |  [Next](python-search.en.md)

## Source and syntax

**Token** A unit of input to the parser. For example, `n += 1` contains a name, an augmented assignment operator and a number. See [lexical analysis](python-02-lexical.en.md).

**Logical line** A line of code after application of the line joining rules. One logical line can span several physical lines.

**Suite** The statements governed by a clause header, such as the indented block executed when an `if` condition is true.

**Expression** A construct that yields an object when evaluated. Examples include `a + 1`, `f()` and `a[i]`.

## Objects and names

**Binding** An association between a name and an object. After `b = a`, both names refer to the same object.

**Scope** A region in which a binding can be addressed by name. A local name can shadow an enclosing binding.

**Namespace** A mapping from names to objects. A module has its own global namespace.

**Closure** A function together with the enclosing bindings it retains. It can access them after the outer call has returned. See [closure lifetime](python-04-scope.en.md#section-4).

**Mutable object** An object whose contents can change in place. If two names designate a list, a change made through one is observable through the other.

**Shallow copy** A new container that retains references to the original elements. The list method `a.copy()` creates such a copy.

## Iteration and calls

**Parameter** A name in a function definition that receives an argument. In `def f(x):`, `x` is a parameter.

**Argument** A value supplied in a call. The call `f(2 + 3)` supplies the value 5.

**Iterable** An object from which an iterator can be obtained. Lists, strings and ranges are common sources for `for` loops.

**Iterator** An object that retains traversal state. A call to `next` retrieves the next item or raises `StopIteration` on exhaustion.

**Generator** An iterator created by a function containing `yield` or by a generator expression. It preserves local state across suspensions.

## Runtime environment

**Module** A unit of code with its own namespace. A module can be built into firmware or supplied by a project’s `.py` file.

**Type stub** A `.pyi` file supplying declarations for static analysis. Runtime code needs a separate implementation.

**Frame** The context for an execution of a code block, holding local bindings and the execution position. Recursive calls create separate frames.

**Heap** Memory for objects allocated by the interpreter. Leaving the shell clears this area. See [using the interactive shell](python-shell.en.md).

**Buffer** A region that stores data temporarily. You can write and inspect pixels in the drawing buffer before displaying it with `show_screen`.
