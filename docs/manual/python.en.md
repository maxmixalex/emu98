# CASIO Python reference

Emu98 writes `.py` files to storage memory. The MicroPython interpreter in **PYTHON** mode runs them. The examples target the environment in chapter 14 of the fx-9750GIII software manual, version 3.40. The ROM determines available modules, language features and memory.

## Language and library

| Look up | Entries |
| --- | --- |
| Statements | [Assignment and deletion](python-14-statements.en.md)　[if　for　while](python-05-flow.en.md)　[try　raise](python-09-errors.en.md)　[import](python-08-modules.en.md) |
| Functions | [def](python-06-functions.en.md#def)　[return](python-06-functions.en.md#return)　[lambda](python-06-functions.en.md#lambda)　[global　nonlocal　yield](python-07-scope.en.md) |
| Built-ins | [int　float　str](python-15-builtins.en.md#int)　[range](python-15-builtins.en.md#range)　[len　sum　zip](python-15-builtins.en.md)　[input　print](python-09-errors.en.md) |
| Methods | [list](python-16-methods.en.md#list)　[dict](python-16-methods.en.md#dict)　[str](python-16-methods.en.md#str)　[Slicing and copies](python-04-collections.en.md) |
| Modules | [math](python-10-math.en.md#math)　[random](python-10-math.en.md#random)　[casioplot](python-11-plot.en.md) |
| Editor | [Type analysis and Literal](python-17-types.en.md#literal)　[Deployment](python-08-modules.en.md)　[Debugging](python-13-debug.en.md) |

**Notation**　In signatures, square brackets mark optional arguments and an arrow introduces the return type. In examples enter brackets literally. Editor entries describe desktop tools. The loaded ROM determines runtime support.

## Topics

| Topic | Reference |
| --- | --- |
| [Files and entry points](python-01-files.en.md) | Names, encoding, startup and compatibility |
| [Lines and literals](python-02-lexical.en.md) | Names, comments, indentation, numbers and strings |
| [Assignment and operators](python-03-expressions.en.md) | Unpacking, precedence and short circuits |
| [Sequences and mappings](python-04-collections.en.md) | str, tuple, list, dict, set, slicing and copying |
| [Branches and loops](python-05-flow.en.md) | if, for, range, while, break and comprehensions |
| [Functions and calls](python-06-functions.en.md) | def, argument binding, defaults, return and lambda |
| [Scope and objects](python-07-scope.en.md) | global, nonlocal, closures, class, self and yield |
| [Modules and dependencies](python-08-modules.en.md) | import, from, as, recursive transfer and caching |
| [Input and exceptions](python-09-errors.en.md) | print, input, try, except, finally and raise |
| [Math and random numbers](python-10-math.en.md) | math, random, angle units, domains and bounds |
| [casioplot graphics](python-11-plot.en.md) | Coordinates, color, pixels and text sizes |
| [Editing and type information](python-12-editor.en.md) | Completion, signatures, navigation, zoom and themes |
| [Multi-file debugging](python-13-debug.en.md) | Breakpoints, stepping, call stack, variables and snapshots |
| [Simple statements and loops](python-14-statements.en.md) | Targets, assignment order, del, pass and loop else |
| [Built-in functions](python-15-builtins.en.md) | Conversion, ranges, aggregation, enumeration and pairing |
| [Container methods](python-16-methods.en.md) | Return values and mutations for lists, dictionaries and strings |
| [Editor type reference](python-17-types.en.md) | Results, allowed values, imports and firmware limits |
