# CASIO Python language reference

Emu98 runs programs in the calculator ROM's MicroPython interpreter. The editor uses Astral ty to analyze source. The calculator OS determines which syntax and modules work, how much memory is available, and which errors occur at run time.

## Files and entry points

A script is a **.py** file. Send to calculator writes the current script to the root of storage memory. For compatibility, use ASCII source and a name of up to eight letters or digits beginning with a letter. Some calculator editors accept up to 150 lines of 127 characters each. The desktop editor can read and write UTF-8.

Press **F5** to send and debug. The calculator imports the module and executes top-level statements in source order. Code guarded by a test for __name__ equal to "__main__" may never run. With no breakpoints, execution stops at the first executable line.

## Lexical rules and indentation

Names are case-sensitive. Identifiers use letters, digits and underscores and cannot start with a digit. A reserved word cannot be a name. Outside a string, # begins a comment that ends at the next line break. Single and double quotes enclose strings. Triple quotes allow line breaks. A backslash starts an escape such as \\n or \\t.

A logical line normally contains one statement. Expressions in parentheses, brackets and braces can span lines. A compound statement header ends in a colon. Indent its body consistently. The editor inserts spaces for Tab. Use four spaces per level and dedent to finish a block.

## Types and assignment

Write integers in decimal or use 0b for binary, 0o for octal and 0x for hexadecimal. A decimal point or exponent produces a float. Floating-point results can have rounding errors. True and False are Boolean values. None represents the absence of a value.

The assignment operator = binds the right-hand value to a name or updates an item or attribute. Augmented assignment such as +=, -= and *= performs an operation and stores the result. Comma-separated targets unpack an iterable of the corresponding length.

```python
a, b = 2, 5
a, b = b, a
a += 1
print(a, b)
```

## Operators and precedence

The following groups run from high to low precedence. Most operators in a group associate to the left. Exponentiation associates to the right. Parenthesize a negative base.

Calls, subscriptions and attribute access. Power **. Unary plus, unary minus and bitwise inversion ~. Multiplication *, division /, floor division // and remainder %. Addition and subtraction. Shifts << and >>. Bitwise AND &, XOR ^ and OR |. Comparisons and membership. Logical not, and, or. Conditional expressions of the form x if test else y.

Use ==, !=, <, <=, > and >= for comparisons. Use in or not in for membership and is or is not for object identity. Comparisons can be chained. The short-circuit operators and and or return one of their operands. False, None, zero, empty strings and empty containers test false.

## Strings, sequences and dictionaries

Strings and tuples are immutable. Lists can be modified. Indexes start at zero and -1 selects the last item. A slice a[start:stop:step] includes start and excludes stop. The default step is 1. The list method append adds an element and pop removes and returns one. len counts elements.

A dictionary maps keys to values. Looking up a missing key raises KeyError. The get method accepts a default value. Assigning a list to a second name shares the object. Slice the full list for a shallow copy.

```python
a = [2, 3, 5]
b = a[:]
b.append(7)
record = {"last": b[-1]}
print(a, record.get("last", 0))
```

## Branches and loops

**if** checks its condition, then each optional elif in order. Only the first true branch runs. An optional else handles the case where all tests fail.

**for** iterates over a sequence or another iterable. range(stop) starts at zero. range(start, stop, step) permits a negative step and excludes stop. **while** tests before each iteration. break leaves the innermost loop, continue skips to the next iteration and pass does nothing.

```python
total = 0
for i in range(1, 11):
    if i % 2 == 0:
        continue
    total += i
print(total)
```

## Functions, arguments and return values

**def** introduces the function name, parenthesized parameters and a colon. Supply arguments when calling. Ordinary parameters with defaults follow required parameters. Default expressions run when the function is defined. return ends the call with the specified value. A bare return or falling off the end returns None.

```python
def power(x, n=2):
    return x ** n

print(power(5), power(2, 3))
```

A function can be passed as a value. A lambda expression takes parameters, a colon and a single expression that supplies the result.

## Scope, closures and nonlocal assignment

Assignment inside a function normally creates a local binding for this call. Name lookup checks the current scope, enclosing functions, the module and built-ins. global selects the module binding. nonlocal selects an existing binding in an enclosing function.

An inner function can retain a variable after the outer call returns. Closures created in the same call may share a variable. Separate calls can keep independent values. The debugger distinguishes parameters, captured locals and bindings from an enclosing function.

```python
def counter(n):
    def step():
        nonlocal n
        n += 1
        return n
    return step

a = counter(4)
b = counter(9)
print(a(), b(), a())
```

## Imports and projects

Use **import** and qualify members with a dot. Use **from** to import specific names and as to select an alias. Omit .py from the module name. Keep the following two files together. Send each one to the calculator root before running. F5 sends only the current file.

Save this file as arith.py.

```python
def twice(x):
    return 2 * x
```

Save this file as main.py.

```python
from arith import twice
print(twice(21))
```

For local scripts the language server reads adjacent modules. Opening a script from storage memory loads Python modules from the same root for analysis. Reopen the script to refresh that copy. Restart the Python shell if the interpreter still uses an earlier import.

## Input, output and exceptions

**print** converts objects to text and displays them. **input** returns a line of text. Use int or float for numeric input. **try** encloses operations that may fail. except handles matching exceptions. finally runs on leaving the protected block. Use raise to signal an exception explicitly.

```python
try:
    n = int(input("n? "))
    print(10 / n)
except ValueError:
    print("Integer required")
except ZeroDivisionError:
    print("Zero")
```

## Mathematics and graphics

**math** supplies pi, sqrt, sin, cos, tan and log, among others. Angles are in radians. In **random**, random() returns a pseudorandom float from zero up to but excluding one. randint(a, b) includes both endpoints. Availability depends on the OS.

On systems with **casioplot**, the origin is at the upper left. The x coordinate increases to the right and y increases downwards. Use black (0, 0, 0) or white (255, 255, 255) on monochrome displays.

**clear_screen()** clears the graphics buffer. **set_pixel(x, y, color)** sets a pixel. **get_pixel(x, y)** reads one. **draw_string(x, y, text, color, size)** draws text with size "small", "medium" or "large". **show_screen()** displays the buffer. Trailing color and size arguments can be omitted.

```python
import casioplot as cp
cp.clear_screen()
for x in range(40):
    cp.set_pixel(x, x)
cp.draw_string(45, 10, "Line")
cp.show_screen()
```

## Editing and debugging commands

**Ctrl+Space** opens completions. Hover for types, signatures, documentation and any available value at a debugger stop. Ctrl+click an underlined name or press F12 for its definition. Handle unsaved changes before switching files. Click the gutter or press F9 to toggle a breakpoint.

**F10** steps over, **F11** steps in, **Shift+F11** steps out, **F5** continues and **Shift+F5** interrupts and detaches. Debugging uses the calculator interpreter. Desktop Python packages are not installed on the calculator.
