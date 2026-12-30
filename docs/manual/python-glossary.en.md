# Glossary

<a id="section-1"></a>

## Source and syntax

**Token** A unit of input to the parser. For example, `n += 1` contains a name, an augmented assignment operator and a number. See [lexical analysis](python-02-lexical.en.md).

**Logical line** A line of code after application of the line joining rules. One logical line can span several physical lines.

**Suite** The statements governed by a clause header, such as the indented block executed when an [`if`](python-07-flow.en.md#section-1) condition is true.

**Expression** A piece of syntax that can be evaluated. Expressions combine literals, names, attribute access, operators and function calls. Examples include `a + 1`, `f()` and `a[i]`. In the statement `return a`, only `a` is an expression.

**Statement** A unit of execution such as `return value` or `a[i] = x`. Statements can bind names, change objects, transfer control or perform input and output. An expression statement evaluates an expression and discards its result when a script runs.

**Literal** Source notation for a value. In `-3` the token `3` is an integer literal and the minus sign is a unary operator. Quoting the digits produces a string literal.

**Target** The destination of an assignment or unpacking operation. In `i, a[i] = 1, 4` the first target binds a name and the second stores an item in a container. See [assignment targets](python-06-statements.en.md#section-1).

**Comprehension** An expression constructing a container with one or more [`for`](python-07-flow.en.md#section-2) clauses and optional `if` clauses. For example, `[x*x for x in values if x > 0]` collects the squares of the positive values in order.

**Dictionary display** A brace-delimited collection of key-value pairs or a dictionary comprehension. The expression `{"x": 3}` creates a dictionary with one item.

<a id="section-2"></a>

## Objects and names

**Binding** An association between a name and an object. After `b = a`, both names refer to the same object.

**Scope** A region in which a binding can be addressed by name. A local name can shadow an enclosing binding.

**Namespace** A mapping from names to objects. Local, global and built-in names occupy distinct namespaces. Namespaces support modularity by preventing naming conflicts. For example, two modules can both define `read`, referred to as `a.read` and `b.read`.

**Closure** A function together with the enclosing bindings it retains. It can access them after the outer call has returned. See [closure lifetime](python-04-scope.en.md#section-4).

**Mutable object** An object whose contents can change in place. If two names designate a list, a change made through one is observable through the other.

**Shallow copy** A new container that retains references to the original elements. The list method `a.copy()` creates such a copy.

**Identity** The property tested by `is`. Two lists can contain equal elements yet have distinct identities. Use `is None` to distinguish an absent result from a numeric zero.

**Hashable** An object is hashable if its hash value never changes during its lifetime and it can be compared with other objects. Hashable objects that compare equal must have the same hash value. Dictionary keys and set members must be hashable. A tuple is hashable only if all of its elements are hashable.

**Slice** A selection of a sequence by start, stop and step. For a forward slice `s[2:5]`, positions 2 through 4 can contribute items. Position 5 is excluded. See [sequence types](python-12-methods.en.md#section-2) for supported steps.

**Sentinel** An object representing a special state. For example, an empty string from [`input`](python-11-builtins.en.md#api-input) can signal the end of a series. If all ordinary values are legitimate data, [`object()`](python-11-builtins.en.md#api-object) can supply a unique marker. See [None](python-12-constants.en.md#api-None).

<a id="section-3"></a>

## Iteration and calls

**Parameter** A named entity in a function or method definition that specifies an argument the function accepts. In `def f(x, scale=1):` both `x` and `scale` are parameters. The latter has a default.

**Argument** A value passed to a function or method in a call. In `f(2 + 3, scale=4)` the expression value 5 is a positional argument and 4 is a keyword argument for `scale`.

**Iterable** An object capable of returning its members one at a time. Examples include lists, strings, tuples and dictionaries. Passing an iterable to the built-in function [`iter`](python-11-builtins.en.md#api-iter) returns an iterator.

**Iterator** An object representing a stream of data. Repeated calls to `next(it)` return successive items. When no further items are available, [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration) is raised. An iterator is itself iterable and returns itself when passed to `iter`.

**Generator** A generator function or a generator iterator, depending on context. A function containing [`yield`](python-06-statements.en.md#section-6) is a generator function. Calling it returns a generator iterator that retains local state between yields. A generator expression creates the same sort of iterator.

**Bound method** A method retrieved through an object that supplies the receiver on a later call. With `put = data.append`, calling `put(3)` appends to the same list even if `data` is later rebound.

**Short-circuit evaluation** Evaluation that stops when further operands cannot change the result. In `s and s[0]` a false first operand prevents the subscription. For an empty list the whole expression yields that list.

**Exhaustion** The state in which an iterator has no more values to yield. A direct [`next`](python-11-builtins.en.md#api-next) call raises `StopIteration`. A [`for`](python-07-flow.en.md#section-2) statement normally ends its traversal at that point.

<a id="section-4"></a>

## Runtime environment

**Module** A unit of code with its own namespace. A module can be built into firmware or supplied by a project’s `.py` file.

**Type stub** A `.pyi` file supplying declarations for static analysis. Runtime code needs a separate implementation.

**Frame** The context for an execution of a code block, holding local bindings and the execution position. Recursive calls create separate frames.

**Heap** Memory for objects allocated by the interpreter. Leaving the shell clears this area. See [using the interactive shell](python-shell.en.md).

**Buffer** A region that stores data temporarily. You can write and inspect pixels in the drawing buffer before displaying it with `show_screen`.

**Entry script** The file selected for execution. It is responsible for starting calculations and arranging input and output. The name of a script run from the calculator file list is its module name.

**Breakpoint** A source location where execution should pause. An executable line is identified by its file as well as its line number. Pausing preserves the [active calls](python-18-debug.en.md#section-2) for inspection.

**Exception handler** A clause that receives control when an exception matches its declared class. Handlers in one [`try`](python-09-errors.en.md#section-2) statement are considered in source order. An unmatched exception propagates to the enclosing context.

**Floating-point number** A number represented with a finite-precision significand and an exponent. Different decimal inputs can round to the same floating-point value. See [floating-point arithmetic](python-tfloats.en.md).
